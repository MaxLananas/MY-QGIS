/***************************************************************************
  testqgs3dalgorithms.cpp
  -----------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgs3dalgorithms.h"
#include "qgsalgorithmtessellate.h"
#include "qgsapplication.h"
#include "qgsfeature.h"
#include "qgsgeometry.h"
#include "qgsmultipolygon.h"
#include "qgsprocessingcontext.h"
#include "qgsprocessingfeedback.h"
#include "qgstest.h"

#include <QString>

using namespace Qt::StringLiterals;

namespace
{
  //! Exposes the protected feature entry point for direct testing
  class TestableTessellateAlgorithm : public QgsTessellateAlgorithm
  {
    public:
      using QgsTessellateAlgorithm::processFeature;
  };
} // namespace

class TestQgs3DAlgorithms : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DAlgorithms()
      : QgsTest( u"3D Processing Algorithms"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void providerRegistration();
    void tessellateSimplePolygon();
    void tessellateMultipartPolygon();
    void tessellateZPolygon();
    void tessellateInvalidInputs();
};

void TestQgs3DAlgorithms::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DAlgorithms::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DAlgorithms::providerRegistration()
{
  Qgs3DAlgorithms provider;
  QCOMPARE( provider.id(), u"3d"_s );
  QCOMPARE( provider.name(), u"QGIS (3D)"_s );
  QVERIFY( provider.svgIconPath().contains( u"providerQgis.svg"_s ) );
  QVERIFY( provider.supportsNonFileBasedOutput() );

  const QList<const QgsProcessingAlgorithm *> algorithms = provider.algorithms();
  QCOMPARE( algorithms.size(), 1 );
  QCOMPARE( algorithms.at( 0 )->name(), u"tessellate"_s );
}

void TestQgs3DAlgorithms::tessellateSimplePolygon()
{
  TestableTessellateAlgorithm algorithm;
  QgsProcessingContext context;
  QgsProcessingFeedback feedback;

  QgsFeature input;
  input.setId( 7 );
  input.setGeometry( QgsGeometry::fromWkt( u"Polygon((0 0, 10 0, 10 10, 0 10, 0 0))"_s ) );

  const QgsFeatureList output = algorithm.processFeature( input, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( output.at( 0 ).hasGeometry() );

  const QgsGeometry geometry = output.at( 0 ).geometry();
  QVERIFY( !geometry.isEmpty() );
  QCOMPARE( geometry.type(), Qgis::GeometryType::Polygon );
  QVERIFY( geometry.isMultipart() );
  QVERIFY( !geometry.constGet()->is3D() );

  const QgsMultiPolygonXY triangles = geometry.asMultiPolygon();
  QVERIFY( triangles.size() >= 2 );
  for ( const QgsPolygonXY &triangle : std::as_const( triangles ) )
  {
    QVERIFY( !triangle.isEmpty() );
    QCOMPARE( triangle.at( 0 ).size(), 4 ); // three corners plus the closing point
  }

  const QgsRectangle bounds = geometry.boundingBox();
  QVERIFY( qgsDoubleNear( bounds.xMinimum(), 0.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.xMaximum(), 10.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.yMinimum(), 0.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.yMaximum(), 10.0, 1e-8 ) );
}

void TestQgs3DAlgorithms::tessellateMultipartPolygon()
{
  TestableTessellateAlgorithm algorithm;
  QgsProcessingContext context;
  QgsProcessingFeedback feedback;

  QgsFeature input;
  input.setGeometry( QgsGeometry::fromWkt( u"MultiPolygon(((0 0, 5 0, 5 5, 0 5, 0 0)),((6 6, 10 6, 10 10, 6 10, 6 6)))"_s ) );

  const QgsFeatureList output = algorithm.processFeature( input, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( output.at( 0 ).hasGeometry() );

  const QgsGeometry geometry = output.at( 0 ).geometry();
  QVERIFY( !geometry.isEmpty() );
  QVERIFY( geometry.isMultipart() );
  QVERIFY( geometry.asMultiPolygon().size() >= 4 );

  const QgsRectangle bounds = geometry.boundingBox();
  QVERIFY( qgsDoubleNear( bounds.xMinimum(), 0.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.xMaximum(), 10.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.yMinimum(), 0.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.yMaximum(), 10.0, 1e-8 ) );
}

void TestQgs3DAlgorithms::tessellateZPolygon()
{
  TestableTessellateAlgorithm algorithm;
  QgsProcessingContext context;
  QgsProcessingFeedback feedback;

  QgsFeature input;
  input.setGeometry( QgsGeometry::fromWkt( u"Polygon Z ((0 0 5, 10 0 5, 10 10 5, 0 10 5, 0 0 5))"_s ) );
  QVERIFY( input.geometry().constGet()->is3D() );

  // 3D input always takes the poly2tri backend and must keep its Z values
  const QgsFeatureList output = algorithm.processFeature( input, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( output.at( 0 ).hasGeometry() );

  const QgsGeometry geometry = output.at( 0 ).geometry();
  QVERIFY( !geometry.isEmpty() );
  QVERIFY( geometry.constGet()->is3D() );
  QVERIFY( geometry.asMultiPolygon().size() >= 2 );

  const QgsRectangle bounds = geometry.boundingBox();
  QVERIFY( qgsDoubleNear( bounds.xMinimum(), 0.0, 1e-8 ) );
  QVERIFY( qgsDoubleNear( bounds.xMaximum(), 10.0, 1e-8 ) );
}

void TestQgs3DAlgorithms::tessellateInvalidInputs()
{
  TestableTessellateAlgorithm algorithm;
  QgsProcessingContext context;
  QgsProcessingFeedback feedback;

  // null geometry passes through untouched
  QgsFeature nullGeometry;
  QgsFeatureList output = algorithm.processFeature( nullGeometry, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( !output.at( 0 ).hasGeometry() );

  // non-polygon input is dropped instead of being mangled
  QgsFeature line;
  line.setGeometry( QgsGeometry::fromWkt( u"LineString(0 0, 10 10)"_s ) );
  output = algorithm.processFeature( line, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( !output.at( 0 ).hasGeometry() );

  // an empty polygon yields an empty result rather than a crash
  QgsFeature empty;
  empty.setGeometry( QgsGeometry::fromWkt( u"Polygon EMPTY"_s ) );
  output = algorithm.processFeature( empty, context, &feedback );
  QCOMPARE( output.size(), 1 );
  QVERIFY( !output.at( 0 ).hasGeometry() || output.at( 0 ).geometry().isEmpty() );
}

QGSTEST_MAIN( TestQgs3DAlgorithms )
#include "testqgs3dalgorithms.moc"
