/***************************************************************************
  testqgs3dterrainsettings.cpp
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
#include <limits>

#include "qgsapplication.h"
#include "qgsdemterrainsettings.h"
#include "qgsflatterrainsettings.h"
#include "qgsonlinedemterrainsettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgs3DTerrainSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DTerrainSettings()
      : QgsTest( u"3D Terrain Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void commonPropertiesRoundTrip();
    void commonPropertiesSanitizeBadValues();
    void demResolutionAndSkirtAreSanitized();
    void oldStyleGeneratorElementIsSanitized();
    void onlineDemResolutionIsSanitized();
};

void TestQgs3DTerrainSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DTerrainSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DTerrainSettings::commonPropertiesRoundTrip()
{
  QgsFlatTerrainSettings original;
  original.setVerticalScale( 2.5 );
  original.setMapTileResolution( 256 );
  original.setMaximumScreenError( 4.5 );
  original.setMaximumGroundError( 0.5 );
  original.setElevationOffset( -12.0 );

  QDomDocument doc;
  QDomElement elem = doc.createElement( u"terrain"_s );
  doc.appendChild( elem );
  QgsReadWriteContext context;
  original.writeXml( elem, context );

  QgsFlatTerrainSettings loaded;
  loaded.readXml( elem, context );

  QGSCOMPARENEAR( loaded.verticalScale(), 2.5, 1e-9 );
  QCOMPARE( loaded.mapTileResolution(), 256 );
  QGSCOMPARENEAR( loaded.maximumScreenError(), 4.5, 1e-9 );
  QGSCOMPARENEAR( loaded.maximumGroundError(), 0.5, 1e-9 );
  QGSCOMPARENEAR( loaded.elevationOffset(), -12.0, 1e-9 );
}

void TestQgs3DTerrainSettings::commonPropertiesSanitizeBadValues()
{
  QDomDocument doc;
  QDomElement elem = doc.createElement( u"terrain"_s );
  elem.setAttribute( u"exaggeration"_s, u"nan"_s );
  elem.setAttribute( u"texture-size"_s, -8 );
  elem.setAttribute( u"max-terrain-error"_s, u"nan"_s );
  elem.setAttribute( u"max-ground-error"_s, u"inf"_s );
  elem.setAttribute( u"elevation-offset"_s, u"nan"_s );
  doc.appendChild( elem );

  QgsFlatTerrainSettings loaded;
  QgsReadWriteContext context;
  loaded.readXml( elem, context );

  // documented defaults survive hostile attribute values
  QGSCOMPARENEAR( loaded.verticalScale(), 1.0, 1e-9 );
  QCOMPARE( loaded.mapTileResolution(), 512 );
  QGSCOMPARENEAR( loaded.maximumScreenError(), 3.0, 1e-9 );
  QGSCOMPARENEAR( loaded.maximumGroundError(), 1.0, 1e-9 );
  QGSCOMPARENEAR( loaded.elevationOffset(), 0.0, 1e-9 );
}

void TestQgs3DTerrainSettings::demResolutionAndSkirtAreSanitized()
{
  QDomDocument doc;
  QDomElement elem = doc.createElement( u"terrain"_s );
  elem.setAttribute( u"layer"_s, u"missing-layer-id"_s );
  elem.setAttribute( u"resolution"_s, 0 ); // would divide by zero when sampling
  elem.setAttribute( u"skirt-height"_s, u"nan"_s );
  doc.appendChild( elem );

  QgsDemTerrainSettings loaded;
  QgsReadWriteContext context;
  loaded.readXml( elem, context );

  QCOMPARE( loaded.resolution(), 16 );
  QGSCOMPARENEAR( loaded.skirtHeight(), 10.0, 1e-9 );

  // valid values are still honoured
  elem.setAttribute( u"resolution"_s, 32 );
  elem.setAttribute( u"skirt-height"_s, 0 );
  QgsDemTerrainSettings reloaded;
  reloaded.readXml( elem, context );
  QCOMPARE( reloaded.resolution(), 32 );
  QGSCOMPARENEAR( reloaded.skirtHeight(), 0.0, 1e-9 );
}

void TestQgs3DTerrainSettings::oldStyleGeneratorElementIsSanitized()
{
  QDomDocument doc;
  QDomElement elem = doc.createElement( u"terrain"_s ); // no layer attribute: legacy layout
  QDomElement generator = doc.createElement( u"generator"_s );
  generator.setAttribute( u"resolution"_s, -4 );
  generator.setAttribute( u"skirt-height"_s, u"nan"_s );
  elem.appendChild( generator );
  doc.appendChild( elem );

  QgsDemTerrainSettings loaded;
  QgsReadWriteContext context;
  loaded.readXml( elem, context );

  QCOMPARE( loaded.resolution(), 16 );
  QGSCOMPARENEAR( loaded.skirtHeight(), 10.0, 1e-9 );
}

void TestQgs3DTerrainSettings::onlineDemResolutionIsSanitized()
{
  QDomDocument doc;
  QDomElement elem = doc.createElement( u"terrain"_s );
  elem.setAttribute( u"resolution"_s, 0 );
  elem.setAttribute( u"skirt-height"_s, u"nan"_s );
  doc.appendChild( elem );

  QgsOnlineDemTerrainSettings loaded;
  QgsReadWriteContext context;
  loaded.readXml( elem, context );

  QCOMPARE( loaded.resolution(), 16 );
  QGSCOMPARENEAR( loaded.skirtHeight(), 10.0, 1e-9 );
}

QGSTEST_MAIN( TestQgs3DTerrainSettings )
#include "testqgs3dterrainsettings.moc"
