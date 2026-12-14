/***************************************************************************
  testqgsvectorlayer3dtilingsettings.cpp
  ---------------------------------------
  Date                 : December 2026
  Copyright            : (C) 2026 by MaxLananas
 ***************************************************************************/
/***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsabstractvectorlayer3drenderer.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsVectorLayer3DTilingSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsVectorLayer3DTilingSettings()
      : QgsTest( u"Vector Layer 3D Tiling Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();
    void chunkFeatureLimitRoundTrip();
    void hostileChunkFeatureLimitKeepsDefault();
};

void TestQgsVectorLayer3DTilingSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsVectorLayer3DTilingSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsVectorLayer3DTilingSettings::chunkFeatureLimitRoundTrip()
{
  QgsVectorLayer3DTilingSettings settings;
  QCOMPARE( settings.maximumChunkFeatures(), 1000 );

  settings.setMaximumChunkFeatures( 250 );
  QDomDocument doc;
  QDomElement root = doc.createElement( u"renderer"_s );
  doc.appendChild( root );
  settings.writeXml( root );

  QgsVectorLayer3DTilingSettings loaded;
  loaded.readXml( root );
  QCOMPARE( loaded.maximumChunkFeatures(), 250 );
}

void TestQgsVectorLayer3DTilingSettings::hostileChunkFeatureLimitKeepsDefault()
{
  QgsVectorLayer3DTilingSettings settings;
  settings.setMaximumChunkFeatures( 1000 );

  QDomDocument doc;
  QDomElement root = doc.createElement( u"renderer"_s );
  QDomElement tiling = doc.createElement( u"vector-layer-3d-tiling"_s );
  tiling.setAttribute( u"max-chunk-features"_s, u"not-a-number"_s );
  root.appendChild( tiling );
  doc.appendChild( root );

  settings.readXml( root );
  QCOMPARE( settings.maximumChunkFeatures(), 1000 );

  // a zero limit would make every tile fetch no features at all
  tiling.setAttribute( u"max-chunk-features"_s, 0 );
  settings.readXml( root );
  QCOMPARE( settings.maximumChunkFeatures(), 1000 );
}

QGSTEST_MAIN( TestQgsVectorLayer3DTilingSettings )
#include "testqgsvectorlayer3dtilingsettings.moc"
