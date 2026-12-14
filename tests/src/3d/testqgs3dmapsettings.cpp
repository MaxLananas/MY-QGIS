/***************************************************************************
  testqgs3dmapsettings.cpp
  ------------------------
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

#include "qgs3dmapsettings.h"
#include "qgsproject.h"
#include "qgsprojectviewsettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgs3DMapSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DMapSettings()
      : QgsTest( u"3D Map Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void cameraXmlRoundTrip();
    void cameraXmlSanitizesValues();
    void originAndExtentXmlSanitization();
    void eyeDomeLightingXmlSanitization();
};

void TestQgs3DMapSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DMapSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

static QDomElement writeSettings( QDomDocument &doc, Qgs3DMapSettings &settings )
{
  const QgsReadWriteContext context;
  return settings.writeXml( doc, context );
}

void TestQgs3DMapSettings::cameraXmlRoundTrip()
{
  Qgs3DMapSettings settings;
  settings.setFieldOfView( 60.0 );
  settings.setCameraMovementSpeed( 7.5 );
  settings.setProjectionType( Qgis::Map3DProjectionType::Orthographic );

  QDomDocument doc( u"3d"_s );
  const QDomElement root = writeSettings( doc, settings );

  Qgs3DMapSettings loaded;
  loaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( loaded.fieldOfView(), 60.0 );
  QCOMPARE( loaded.cameraMovementSpeed(), 7.5 );
  QCOMPARE( loaded.projectionType(), Qgis::Map3DProjectionType::Orthographic );
}

void TestQgs3DMapSettings::cameraXmlSanitizesValues()
{
  Qgs3DMapSettings settings;
  QDomDocument doc( u"3d"_s );
  const QDomElement root = writeSettings( doc, settings );

  QDomElement camera = root.firstChildElement( u"camera"_s );
  QVERIFY( !camera.isNull() );
  camera.setAttribute( u"field-of-view"_s, u"nan"_s );
  camera.setAttribute( u"projection-type"_s, u"42"_s );
  camera.setAttribute( u"camera-movement-speed"_s, u"-3"_s );

  Qgs3DMapSettings loaded;
  loaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( loaded.fieldOfView(), 45.0 );
  QCOMPARE( loaded.projectionType(), Qgis::Map3DProjectionType::Perspective );
  QCOMPARE( loaded.cameraMovementSpeed(), 5.0 );

  // out-of-range but finite values are rejected as well
  camera.setAttribute( u"field-of-view"_s, u"200"_s );
  camera.setAttribute( u"camera-movement-speed"_s, u"0"_s );
  Qgs3DMapSettings reloaded;
  reloaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( reloaded.fieldOfView(), 45.0 );
  QCOMPARE( reloaded.cameraMovementSpeed(), 5.0 );
}

void TestQgs3DMapSettings::originAndExtentXmlSanitization()
{
  Qgs3DMapSettings settings;
  QDomDocument doc( u"3d"_s );
  const QDomElement root = writeSettings( doc, settings );

  QDomElement origin = root.firstChildElement( u"origin"_s );
  QVERIFY( !origin.isNull() );
  origin.setAttribute( u"x"_s, u"nan"_s );

  QDomElement extent = root.firstChildElement( u"extent"_s );
  QVERIFY( !extent.isNull() );
  extent.setAttribute( u"yMin"_s, u"inf"_s );

  Qgs3DMapSettings loaded;
  loaded.readXml( root, QgsReadWriteContext() );

  const QgsVector3D originVector = loaded.origin();
  QCOMPARE( originVector.x(), 0.0 );
  QCOMPARE( originVector.y(), 0.0 );
  QCOMPARE( originVector.z(), 0.0 );

  // a non-finite extent never survives into the settings
  QVERIFY( loaded.extent().isFinite() );

  // valid values survive
  origin.setAttribute( u"x"_s, u"12.5"_s );
  extent.setAttribute( u"yMin"_s, u"20"_s );
  extent.setAttribute( u"xMin"_s, u"10"_s );
  extent.setAttribute( u"xMax"_s, u"30"_s );
  extent.setAttribute( u"yMax"_s, u"40"_s );
  Qgs3DMapSettings reloaded;
  reloaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( reloaded.origin().x(), 12.5 );
  QCOMPARE( reloaded.extent(), QgsRectangle( 10, 20, 30, 40 ) );
}

void TestQgs3DMapSettings::eyeDomeLightingXmlSanitization()
{
  Qgs3DMapSettings settings;
  QDomDocument doc( u"3d"_s );
  const QDomElement root = writeSettings( doc, settings );

  QDomElement eyeDome = root.firstChildElement( u"eye-dome-lighting"_s );
  QVERIFY( !eyeDome.isNull() );
  eyeDome.setAttribute( u"eye-dome-lighting-strength"_s, u"nan"_s );

  Qgs3DMapSettings loaded;
  loaded.readXml( root, QgsReadWriteContext() );
  // whatever the attribute parser makes of "nan", the stored strength must be
  // a finite value that the shader can consume
  QVERIFY( std::isfinite( loaded.eyeDomeLightingStrength() ) );

  eyeDome.setAttribute( u"eye-dome-lighting-strength"_s, u"-5"_s );
  Qgs3DMapSettings negative;
  negative.readXml( root, QgsReadWriteContext() );
  QCOMPARE( negative.eyeDomeLightingStrength(), 1000.0 );

  eyeDome.setAttribute( u"eye-dome-lighting-strength"_s, u"500.25"_s );
  Qgs3DMapSettings valid;
  valid.readXml( root, QgsReadWriteContext() );
  QCOMPARE( valid.eyeDomeLightingStrength(), 500.25 );
}

QGSTEST_MAIN( TestQgs3DMapSettings )
#include "testqgs3dmapsettings.moc"
