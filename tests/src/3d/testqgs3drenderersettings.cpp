/***************************************************************************
  testqgs3drenderersettings.cpp
  -----------------------------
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

#include "qgsannotationlayer3drenderer.h"
#include "qgspointcloud3dsymbol.h"
#include "qgspointcloudlayer3drenderer.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"
#include "qgstiledscenelayer3drenderer.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgs3DRendererSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DRendererSettings()
      : QgsTest( u"3D Renderer Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void annotationZOffsetSanitization();
    void pointCloudRendererSanitization();
    void tiledSceneRendererSanitization();
    void pointCloudSymbolSanitization();
};

void TestQgs3DRendererSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DRendererSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DRendererSettings::annotationZOffsetSanitization()
{
  const QgsReadWriteContext context;

  QgsAnnotationLayer3DRenderer renderer;
  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"renderer"_s );
  elem.setAttribute( u"offset"_s, u"12.5"_s );
  renderer.readXml( elem, context );
  QCOMPARE( renderer.zOffset(), 12.5 );

  QDomElement hostile = doc.createElement( u"renderer"_s );
  hostile.setAttribute( u"offset"_s, u"nan"_s );
  QgsAnnotationLayer3DRenderer sanitized;
  sanitized.readXml( hostile, context );
  // whatever the attribute parser makes of "nan", the stored offset must stay
  // finite so annotations do not leave the scene
  QVERIFY( std::isfinite( sanitized.zOffset() ) );
}

void TestQgs3DRendererSettings::pointCloudRendererSanitization()
{
  const QgsReadWriteContext context;

  QgsPointCloudLayer3DRenderer renderer;
  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"renderer"_s );
  elem.setAttribute( u"max-screen-error"_s, u"2.5"_s );
  elem.setAttribute( u"overview-switching-scale"_s, u"4.0"_s );
  renderer.readXml( elem, context );
  QCOMPARE( renderer.maximumScreenError(), 2.5 );
  QCOMPARE( renderer.overviewSwitchingScale(), 4.0 );

  QDomElement hostile = doc.createElement( u"renderer"_s );
  hostile.setAttribute( u"max-screen-error"_s, u"nan"_s );
  hostile.setAttribute( u"overview-switching-scale"_s, u"-1"_s );
  QgsPointCloudLayer3DRenderer sanitized;
  sanitized.readXml( hostile, context );
  QCOMPARE( sanitized.maximumScreenError(), 3.0 );
  QCOMPARE( sanitized.overviewSwitchingScale(), 1.0 );

  // a zero screen error would never satisfy the subdivision test
  QDomElement zero = doc.createElement( u"renderer"_s );
  zero.setAttribute( u"max-screen-error"_s, u"0"_s );
  QgsPointCloudLayer3DRenderer zeroRead;
  zeroRead.readXml( zero, context );
  QCOMPARE( zeroRead.maximumScreenError(), 3.0 );
}

void TestQgs3DRendererSettings::tiledSceneRendererSanitization()
{
  const QgsReadWriteContext context;

  QgsTiledSceneLayer3DRenderer renderer;
  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"renderer"_s );
  elem.setAttribute( u"max-screen-error"_s, u"8"_s );
  renderer.readXml( elem, context );
  QCOMPARE( renderer.maximumScreenError(), 8.0 );

  QDomElement hostile = doc.createElement( u"renderer"_s );
  hostile.setAttribute( u"max-screen-error"_s, u"inf"_s );
  QgsTiledSceneLayer3DRenderer sanitized;
  sanitized.readXml( hostile, context );
  QCOMPARE( sanitized.maximumScreenError(), 16.0 );
}

void TestQgs3DRendererSettings::pointCloudSymbolSanitization()
{
  const QgsReadWriteContext context;

  // color ramp bounds
  QgsColorRampPointCloud3DSymbol symbol;
  symbol.setColorRampShaderMinMax( 2.0, 9.0 );

  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"symbol"_s );
  elem.setAttribute( u"type"_s, u"color-ramp"_s );
  symbol.writeXml( elem, context );

  QgsColorRampPointCloud3DSymbol loaded;
  loaded.readXml( elem, context );
  QCOMPARE( loaded.colorRampShaderMin(), 2.0 );
  QCOMPARE( loaded.colorRampShaderMax(), 9.0 );

  elem.setAttribute( u"color-ramp-shader-min"_s, u"nan"_s );
  elem.setAttribute( u"color-ramp-shader-max"_s, u"inf"_s );
  QgsColorRampPointCloud3DSymbol sanitized;
  sanitized.readXml( elem, context );
  // the stored ramp bounds must always be finite
  QVERIFY( std::isfinite( sanitized.colorRampShaderMin() ) );
  QVERIFY( std::isfinite( sanitized.colorRampShaderMax() ) );

  // category point sizes (only the classification symbol carries categories)
  QgsClassificationPointCloud3DSymbol withCategories;
  QDomElement catDocElem = doc.createElement( u"symbol"_s );
  catDocElem.setAttribute( u"type"_s, u"classification"_s );
  QDomElement cats = doc.createElement( u"categories"_s );
  QDomElement cat = doc.createElement( u"category"_s );
  cat.setAttribute( u"value"_s, u"1"_s );
  cat.setAttribute( u"pointSize"_s, u"3.5"_s );
  cats.appendChild( cat );
  catDocElem.appendChild( cats );
  withCategories.readXml( catDocElem, context );
  QCOMPARE( withCategories.categoriesList().size(), 1 );
  QCOMPARE( withCategories.categoriesList().at( 0 ).pointSize(), 3.5 );

  // mutating the live DOM node is enough for the next readXml call
  cat.setAttribute( u"pointSize"_s, u"nan"_s );
  QgsClassificationPointCloud3DSymbol sanitizedCats;
  sanitizedCats.readXml( catDocElem, context );
  QCOMPARE( sanitizedCats.categoriesList().size(), 1 );
  QCOMPARE( sanitizedCats.categoriesList().at( 0 ).pointSize(), 0.0 );
}

QGSTEST_MAIN( TestQgs3DRendererSettings )
#include "testqgs3drenderersettings.moc"
