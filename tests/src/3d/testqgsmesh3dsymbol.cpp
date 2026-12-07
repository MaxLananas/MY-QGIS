/***************************************************************************
  testqgsmesh3dsymbol.cpp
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

#include "qgsapplication.h"
#include "qgsmesh3dsymbol.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsMesh3DSymbol : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsMesh3DSymbol()
      : QgsTest( u"Mesh 3D Symbol"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void xmlRoundTrip();
    void invalidRenderingStyleFallsBackToDefault();
    void missingAdvancedSettingsIsSafe();
};

void TestQgsMesh3DSymbol::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsMesh3DSymbol::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsMesh3DSymbol::xmlRoundTrip()
{
  QgsMesh3DSymbol original;
  original.setEnabled( true );
  original.setAltitudeClamping( Qgis::AltitudeClamping::Absolute );
  original.setHeight( 12.5f );
  original.setAddBackFaces( true );
  original.setCullingMode( Qgs3DTypes::FrontAndBack );
  original.setSmoothedTriangles( true );
  original.setWireframeEnabled( true );
  original.setWireframeLineWidth( 2.5 );
  original.setWireframeLineColor( Qt::red );
  original.setLevelOfDetailIndex( 3 );
  original.setVerticalScale( 3.5 );
  original.setVerticalDatasetGroupIndex( 2 );
  original.setIsVerticalMagnitudeRelative( true );
  original.setRenderingStyle( QgsMesh3DSymbol::RenderingStyle::ColorRamp2DRendering );
  original.setArrowsEnabled( true );
  original.setArrowsSpacing( 50.0 );

  QDomDocument doc;
  QDomElement elem = doc.createElement( u"mesh3d"_s );
  doc.appendChild( elem );
  QgsReadWriteContext context;
  original.writeXml( elem, context );

  QgsMesh3DSymbol loaded;
  loaded.readXml( elem, context );

  QCOMPARE( loaded.altitudeClamping(), Qgis::AltitudeClamping::Absolute );
  QCOMPARE( loaded.height(), 12.5f );
  QVERIFY( loaded.addBackFaces() );
  QCOMPARE( loaded.cullingMode(), Qgs3DTypes::FrontAndBack );
  QVERIFY( loaded.smoothedTriangles() );
  QVERIFY( loaded.wireframeEnabled() );
  QGSCOMPARENEAR( loaded.wireframeLineWidth(), 2.5, 1e-9 );
  QCOMPARE( loaded.wireframeLineColor(), QColor( Qt::red ) );
  QCOMPARE( loaded.levelOfDetailIndex(), 3 );
  QGSCOMPARENEAR( loaded.verticalScale(), 3.5, 1e-9 );
  QCOMPARE( loaded.verticalDatasetGroupIndex(), 2 );
  QVERIFY( loaded.isVerticalMagnitudeRelative() );
  QCOMPARE( loaded.renderingStyle(), QgsMesh3DSymbol::RenderingStyle::ColorRamp2DRendering );
  QVERIFY( loaded.arrowsEnabled() );
  QGSCOMPARENEAR( loaded.arrowsSpacing(), 50.0, 1e-9 );
}

void TestQgsMesh3DSymbol::invalidRenderingStyleFallsBackToDefault()
{
  QDomDocument doc;
  QDomElement root = doc.createElement( u"mesh3d"_s );
  QDomElement advanced = doc.createElement( u"advanced-settings"_s );
  advanced.setAttribute( u"texture-type"_s, 99 ); // not a valid RenderingStyle value
  root.appendChild( advanced );
  doc.appendChild( root );

  QgsMesh3DSymbol loaded;
  QgsReadWriteContext context;
  loaded.readXml( root, context );

  QCOMPARE( loaded.renderingStyle(), QgsMesh3DSymbol::RenderingStyle::SingleColor );
}

void TestQgsMesh3DSymbol::missingAdvancedSettingsIsSafe()
{
  QDomDocument doc;
  QDomElement root = doc.createElement( u"mesh3d"_s );
  doc.appendChild( root );

  QgsMesh3DSymbol loaded;
  QgsReadWriteContext context;
  loaded.readXml( root, context );

  // absent sections keep the defaults instead of producing invalid state
  QCOMPARE( loaded.renderingStyle(), QgsMesh3DSymbol::RenderingStyle::SingleColor );
  QVERIFY( !loaded.wireframeEnabled() );
}

QGSTEST_MAIN( TestQgsMesh3DSymbol )
#include "testqgsmesh3dsymbol.moc"
