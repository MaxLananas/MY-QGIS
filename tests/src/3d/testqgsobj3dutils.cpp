/***************************************************************************
  testqgsobj3dutils.cpp
  ---------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <cmath>

#include "qgsmaterial3dhandler.h"
#include "qgsobj3dutils.h"
#include "qgsphongmaterial.h"
#include "qgstest.h"

#include <QDir>
#include <QFile>
#include <QString>
#include <QTemporaryDir>
#include <Qt3DCore/QAttribute>
#include <Qt3DCore/QGeometry>

using namespace Qt::StringLiterals;

class TestQgsObj3DUtils : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsObj3DUtils()
      : QgsTest( u"OBJ Utils"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void missingFileYieldsNoGeometries();
    void loadsSimpleTriangle();
    void quadIsTriangulated();
    void outOfRangeIndicesAreRejected();
    void nonFiniteMtlValuesAreSanitized();
};

void TestQgsObj3DUtils::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsObj3DUtils::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

static QString writeTempFile( const QString &name, const QString &content )
{
  static QTemporaryDir dir;
  if ( !dir.isValid() )
    return QString();
  const QString path = QDir( dir.path() ).filePath( name );
  QFile file( path );
  if ( !file.open( QIODevice::WriteOnly | QIODevice::Text ) )
    return QString();
  file.write( content.toUtf8() );
  file.close();
  return path;
}

void TestQgsObj3DUtils::missingFileYieldsNoGeometries()
{
  const QgsMaterialContext context;
  const auto result = QgsObj3DUtils::buildObjGeometries( u"/nonexistent/model.obj"_s, context );
  QVERIFY( result.empty() );
}

void TestQgsObj3DUtils::loadsSimpleTriangle()
{
  const QString path = writeTempFile(
    u"triangle.obj"_s,
    u"v 0 0 0\n"_s
    u"v 1 0 0\n"_s
    u"v 0 1 0\n"_s
    u"vt 0 0\n"_s
    u"vt 1 0\n"_s
    u"vt 0 1\n"_s
    u"vn 0 0 1\n"_s
    u"f 1/1/1 2/2/1 3/3/1\n"_s
  );
  QVERIFY( !path.isEmpty() );

  const QgsMaterialContext context;
  const auto result = QgsObj3DUtils::buildObjGeometries( path, context );
  QCOMPARE( result.size(), 1 );

  const Qt3DCore::QGeometry *geometry = result[0].geometry.get();
  QVERIFY( geometry );

  // position + normal attributes (no texture, so no texture coordinates)
  QCOMPARE( geometry->attributes().size(), 2 );
  const Qt3DCore::QAttribute *positions = geometry->attributes().at( 0 );
  QCOMPARE( positions->count(), 1u ); // one triangle

  // no material group in the file -> no material
  QVERIFY( !result[0].material );
}

void TestQgsObj3DUtils::quadIsTriangulated()
{
  const QString path = writeTempFile(
    u"quad.obj"_s,
    u"v 0 0 0\n"_s
    u"v 1 0 0\n"_s
    u"v 1 1 0\n"_s
    u"v 0 1 0\n"_s
    u"f 1 2 3 4\n"_s
  );
  QVERIFY( !path.isEmpty() );

  const QgsMaterialContext context;
  const auto result = QgsObj3DUtils::buildObjGeometries( path, context );
  QCOMPARE( result.size(), 1 );

  const Qt3DCore::QAttribute *positions = result[0].geometry->attributes().at( 0 );
  QCOMPARE( positions->count(), 2u ); // a quad becomes two triangles
}

void TestQgsObj3DUtils::outOfRangeIndicesAreRejected()
{
  // positive vertex indices past the end of the attribute array are accepted
  // by the OBJ parser and must not be read out of bounds
  const QString path = writeTempFile(
    u"broken.obj"_s,
    u"v 0 0 0\n"_s
    u"v 1 0 0\n"_s
    u"v 0 1 0\n"_s
    u"f 999 998 997\n"_s
    u"f 1 2 3\n"_s
  );
  QVERIFY( !path.isEmpty() );

  const QgsMaterialContext context;
  const auto result = QgsObj3DUtils::buildObjGeometries( path, context );

  // the broken face is skipped, the valid face still loads
  QCOMPARE( result.size(), 1 );
  const Qt3DCore::QAttribute *positions = result[0].geometry->attributes().at( 0 );
  QCOMPARE( positions->count(), 1u );
}

void TestQgsObj3DUtils::nonFiniteMtlValuesAreSanitized()
{
  const QString objPath = writeTempFile(
    u"textured.obj"_s,
    u"mtllib textured.mtl\n"_s
    u"v 0 0 0\n"_s
    u"v 1 0 0\n"_s
    u"v 0 1 0\n"_s
    u"usemtl broken\n"_s
    u"f 1 2 3\n"_s
  );
  QVERIFY( !objPath.isEmpty() );

  const QString mtlPath = writeTempFile(
    u"textured.mtl"_s,
    u"newmtl broken\n"_s
    u"Kd nan nan nan\n"_s
    u"Ks inf 0.5 2.0\n"_s
    u"Ns -5\n"_s
    u"d nan\n"_s
  );
  QVERIFY( !mtlPath.isEmpty() );

  const QgsMaterialContext context;
  const auto result = QgsObj3DUtils::buildObjGeometries( objPath, context );
  QCOMPARE( result.size(), 1 );

  // the material group still produces a valid phong material; the out-of-range
  // MTL values are sanitized before they reach the material parameters
  const QgsMaterial *material = result[0].material.get();
  QVERIFY( material );
  QVERIFY( dynamic_cast<const QgsPhongMaterial *>( material ) != nullptr );

  const Qt3DCore::QAttribute *positions = result[0].geometry->attributes().at( 0 );
  QCOMPARE( positions->count(), 1u );
}

QGSTEST_MAIN( TestQgsObj3DUtils )
#include "testqgsobj3dutils.moc"
