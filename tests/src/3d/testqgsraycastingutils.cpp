/***************************************************************************
  testqgsraycastingutils.cpp
  -------------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <cstring>
#include <limits>
#include <memory>

#include "qgsray3d.h"
#include "qgsraycastcontext.h"
#include "qgsraycastingutils.h"
#include "qgstest.h"

#include <QString>
#include <QVector>
#include <Qt3DCore/QAttribute>
#include <Qt3DCore/QBuffer>
#include <Qt3DCore/QGeometry>
#include <Qt3DRender/QGeometryRenderer>

using namespace Qt::StringLiterals;

namespace
{
  const QVector<float> TRIANGLE = { -1, -1, 0, 1, -1, 0, 0, 1, 0 };

  std::unique_ptr<Qt3DRender::QGeometryRenderer> makeMesh( const QVector<float> &coordinates = TRIANGLE, uint offset = 0, uint stride = 12 )
  {
    auto renderer = std::make_unique<Qt3DRender::QGeometryRenderer>();
    auto geometry = new Qt3DCore::QGeometry( renderer.get() );
    auto buffer = new Qt3DCore::QBuffer( geometry );
    const qsizetype count = coordinates.size() / 3;
    QByteArray data( offset + count * stride, '\0' );
    for ( qsizetype i = 0; i < count; ++i )
      std::memcpy( data.data() + offset + i * stride, coordinates.constData() + i * 3, 3 * sizeof( float ) );
    buffer->setData( data );
    auto position = new Qt3DCore::QAttribute( geometry );
    position->setName( Qt3DCore::QAttribute::defaultPositionAttributeName() );
    position->setVertexBaseType( Qt3DCore::QAttribute::Float );
    position->setVertexSize( 3 );
    position->setCount( static_cast<int>( count ) );
    position->setByteOffset( static_cast<int>( offset ) );
    position->setByteStride( static_cast<int>( stride ) );
    position->setBuffer( buffer );
    geometry->addAttribute( position );
    renderer->setGeometry( geometry );
    renderer->setPrimitiveType( Qt3DRender::QGeometryRenderer::Triangles );
    renderer->setInstanceCount( 1 );
    return renderer;
  }

  Qt3DCore::QAttribute *addIndices( Qt3DRender::QGeometryRenderer *renderer, Qt3DCore::QAttribute::VertexBaseType type, const QVector<uint> &indices = { 0, 1, 2 }, uint offset = 0 )
  {
    const qsizetype size = type == Qt3DCore::QAttribute::UnsignedByte ? sizeof( uchar ) : type == Qt3DCore::QAttribute::UnsignedShort ? sizeof( ushort ) : sizeof( uint );
    QByteArray data( offset + indices.size() * size, '\0' );
    for ( qsizetype i = 0; i < indices.size(); ++i )
    {
      char *destination = data.data() + offset + i * size;
      if ( type == Qt3DCore::QAttribute::UnsignedByte )
      {
        const uchar value = static_cast<uchar>( indices[i] );
        std::memcpy( destination, &value, sizeof( value ) );
      }
      else if ( type == Qt3DCore::QAttribute::UnsignedShort )
      {
        const ushort value = static_cast<ushort>( indices[i] );
        std::memcpy( destination, &value, sizeof( value ) );
      }
      else
        std::memcpy( destination, &indices[i], sizeof( uint ) );
    }
    auto geometry = renderer->geometry();
    auto buffer = new Qt3DCore::QBuffer( geometry );
    buffer->setData( data );
    auto attribute = new Qt3DCore::QAttribute( geometry );
    attribute->setAttributeType( Qt3DCore::QAttribute::IndexAttribute );
    attribute->setVertexBaseType( type );
    attribute->setVertexSize( 1 );
    attribute->setCount( static_cast<int>( indices.size() ) );
    attribute->setByteOffset( static_cast<int>( offset ) );
    attribute->setBuffer( buffer );
    geometry->addAttribute( attribute );
    return attribute;
  }

  bool intersect( Qt3DRender::QGeometryRenderer *renderer, QVector3D &point, int &triangle, float maximumDistance = 10, const QMatrix4x4 &transform = QMatrix4x4() )
  {
    const QgsRay3D ray( QVector3D( 0, 0, 2 ), QVector3D( 0, 0, -1 ) );
    return QgsRayCastingUtils::rayMeshIntersection( renderer, ray, maximumDistance, transform, point, triangle );
  }
} //namespace

class TestQgsRayCastingUtils : public QObject
{
    Q_OBJECT

  private slots:
    void validLayouts_data();
    void validLayouts();
    void malformedLayouts_data();
    void malformedLayouts();
    void trailingIncompleteTriangle();
    void invalidVertexReferences();
    void closestIntersection();
    void transformedAndLimitedRay();
    void nonFiniteTriangle();
    void contextSanitization();
};

void TestQgsRayCastingUtils::validLayouts_data()
{
  QTest::addColumn<uint>( "offset" );
  QTest::addColumn<uint>( "stride" );
  QTest::addColumn<int>( "indexType" );
  QTest::addColumn<uint>( "indexOffset" );
  for ( uint offset : { 0u, 1u } )
  {
    for ( uint stride : { 12u, 13u, 16u } )
    {
      for ( int type : { -1, int( Qt3DCore::QAttribute::UnsignedByte ), int( Qt3DCore::QAttribute::UnsignedShort ), int( Qt3DCore::QAttribute::UnsignedInt ) } )
      {
        for ( uint indexOffset : { 0u, 1u } )
          QTest::newRow( qPrintable( u"%1-%2-%3-%4"_s.arg( offset ).arg( stride ).arg( type ).arg( indexOffset ) ) ) << offset << stride << type << indexOffset;
      }
    }
  }
}

void TestQgsRayCastingUtils::validLayouts()
{
  QFETCH( uint, offset );
  QFETCH( uint, stride );
  QFETCH( int, indexType );
  QFETCH( uint, indexOffset );
  auto renderer = makeMesh( TRIANGLE, offset, stride );
  if ( indexType >= 0 )
    addIndices( renderer.get(), static_cast<Qt3DCore::QAttribute::VertexBaseType>( indexType ), { 0, 1, 2 }, indexOffset );
  QVector3D point;
  int triangle = -1;
  QVERIFY( intersect( renderer.get(), point, triangle ) );
  QCOMPARE( point, QVector3D( 0, 0, 0 ) );
  QCOMPARE( triangle, 0 );
}

void TestQgsRayCastingUtils::malformedLayouts_data()
{
  QTest::addColumn<int>( "problem" );
  const char *names[] = {
    "null-renderer",
    "no-geometry",
    "no-position",
    "no-position-buffer",
    "wrong-position-type",
    "wrong-position-size",
    "position-offset-overflow",
    "short-position-stride",
    "truncated-positions",
    "inflated-position-count",
    "no-index-buffer",
    "index-offset-overflow",
    "truncated-indices",
    "wrong-index-type",
    "wrong-index-size",
    "unsupported-index-stride",
    "inflated-draw-count",
    "negative-draw-count",
    "inflated-index-count",
    "incomplete-triangle",
    "huge-position-stride"
  };
  for ( int i = 0; i < int( sizeof( names ) / sizeof( names[0] ) ); ++i )
    QTest::newRow( names[i] ) << i;
}

void TestQgsRayCastingUtils::malformedLayouts()
{
  QFETCH( int, problem );
  auto renderer = makeMesh();
  auto position = renderer->geometry()->attributes().first();
  auto indices = addIndices( renderer.get(), Qt3DCore::QAttribute::UnsignedShort );
  switch ( problem )
  {
    case 0:
      break;
    case 1:
      renderer->setGeometry( nullptr );
      break;
    case 2:
      renderer->geometry()->removeAttribute( position );
      break;
    case 3:
      position->setBuffer( nullptr );
      break;
    case 4:
      position->setVertexBaseType( Qt3DCore::QAttribute::Int );
      break;
    case 5:
      position->setVertexSize( 2 );
      break;
    case 6:
      position->setByteOffset( -1 );
      break;
    case 7:
      position->setByteStride( 8 );
      break;
    case 8:
      position->buffer()->setData( position->buffer()->data().chopped( 1 ) );
      break;
    case 9:
      position->setCount( 4 );
      break;
    case 10:
      indices->setBuffer( nullptr );
      break;
    case 11:
      indices->setByteOffset( -1 );
      break;
    case 12:
      indices->buffer()->setData( indices->buffer()->data().chopped( 1 ) );
      break;
    case 13:
      indices->setVertexBaseType( Qt3DCore::QAttribute::Float );
      break;
    case 14:
      indices->setVertexSize( 2 );
      break;
    case 15:
      indices->setByteStride( 4 );
      break;
    case 16:
      renderer->setVertexCount( 4 );
      break;
    case 17:
      renderer->setVertexCount( -1 );
      break;
    case 18:
      indices->setCount( 4 );
      break;
    case 19:
      renderer->setVertexCount( 2 );
      break;
    case 20:
      position->setByteStride( -1 );
      break;
  }
  QVector3D point( 123, 456, 789 );
  int triangle = 42;
  QVERIFY( !intersect( problem == 0 ? nullptr : renderer.get(), point, triangle ) );
  QCOMPARE( point, QVector3D( 123, 456, 789 ) );
  QCOMPARE( triangle, 42 );
}

void TestQgsRayCastingUtils::trailingIncompleteTriangle()
{
  auto renderer = makeMesh();
  addIndices( renderer.get(), Qt3DCore::QAttribute::UnsignedInt, { 0, 1, 2, 0 } );
  QVector3D point;
  int triangle = -1;
  QVERIFY( intersect( renderer.get(), point, triangle ) );
  QCOMPARE( point, QVector3D() );
  QCOMPARE( triangle, 0 );
}

void TestQgsRayCastingUtils::invalidVertexReferences()
{
  auto renderer = makeMesh();
  addIndices( renderer.get(), Qt3DCore::QAttribute::UnsignedInt, { 0, 1, std::numeric_limits<uint>::max(), 0, 1, 2 } );
  QVector3D point;
  int triangle = -1;
  QVERIFY( intersect( renderer.get(), point, triangle ) );
  QCOMPARE( point, QVector3D() );
  QCOMPARE( triangle, 1 );
}

void TestQgsRayCastingUtils::closestIntersection()
{
  auto renderer = makeMesh( { -1, -1, 0, 1, -1, 0, 0, 1, 0, -1, -1, 1, 1, -1, 1, 0, 1, 1 } );
  QVector3D point;
  int triangle = -1;
  QVERIFY( intersect( renderer.get(), point, triangle ) );
  QCOMPARE( point, QVector3D( 0, 0, 1 ) );
  QCOMPARE( triangle, 1 );
}

void TestQgsRayCastingUtils::transformedAndLimitedRay()
{
  auto renderer = makeMesh();
  QVector3D point;
  int triangle = -1;
  QVERIFY( !intersect( renderer.get(), point, triangle, 1 ) );
  QMatrix4x4 transform;
  transform.translate( 0, 0, -3 );
  QVERIFY( intersect( renderer.get(), point, triangle, 10, transform ) );
  QCOMPARE( point, QVector3D( 0, 0, -3 ) );
}

void TestQgsRayCastingUtils::nonFiniteTriangle()
{
  const QgsRay3D ray( QVector3D( 0, 0, 2 ), QVector3D( 0, 0, -1 ) );
  QVector3D uvw;
  float time = 0;
  const float inf = std::numeric_limits<float>::infinity();
  QVERIFY( !QgsRayCastingUtils::rayTriangleIntersection( ray, 10, QVector3D( -inf, 0, 0 ), QVector3D( 1, 0, 0 ), QVector3D( 0, 1, 0 ), uvw, time ) );
}

void TestQgsRayCastingUtils::contextSanitization()
{
  QgsRayCastContext context;
  QVERIFY( context.singleResult() );
  QCOMPARE( context.maximumDistance(), -1.0f );
  QCOMPARE( context.angleThreshold(), 0.0f );

  const float nan = std::numeric_limits<float>::quiet_NaN();
  const float infinity = std::numeric_limits<float>::infinity();

  context.setMaximumDistance( nan );
  QCOMPARE( context.maximumDistance(), -1.0f );
  context.setMaximumDistance( infinity );
  QCOMPARE( context.maximumDistance(), -1.0f );
  context.setMaximumDistance( 42.0f );
  QCOMPARE( context.maximumDistance(), 42.0f );
  // any negative value selects the far plane downstream
  context.setMaximumDistance( -5.0f );
  QCOMPARE( context.maximumDistance(), -5.0f );

  context.setSingleResult( false );
  QVERIFY( !context.singleResult() );

  context.setAngleThreshold( 45.0f );
  QCOMPARE( context.angleThreshold(), 45.0f );
  context.setAngleThreshold( 120.0f );
  QCOMPARE( context.angleThreshold(), 90.0f );
  context.setAngleThreshold( -10.0f );
  QCOMPARE( context.angleThreshold(), 0.0f );
  context.setAngleThreshold( nan );
  QCOMPARE( context.angleThreshold(), 0.0f );
  context.setAngleThreshold( infinity );
  QCOMPARE( context.angleThreshold(), 90.0f );
}

QTEST_GUILESS_MAIN( TestQgsRayCastingUtils )
#include "testqgsraycastingutils.moc"
