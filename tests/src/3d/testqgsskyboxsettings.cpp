/***************************************************************************
  testqgsskyboxsettings.cpp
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

#include <cmath>

#include "qgsreadwritecontext.h"
#include "qgsskyboxsettings.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsSkyboxSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsSkyboxSettings()
      : QgsTest( u"Skybox Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesLightStrength();
};

void TestQgsSkyboxSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsSkyboxSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsSkyboxSettings::defaults()
{
  const QgsSkyboxSettings settings;
  QVERIFY( settings.environmentalLightingEnabled() );
  QCOMPARE( settings.environmentalLightStrength(), 1.0 );
}

void TestQgsSkyboxSettings::xmlRoundTrip()
{
  QgsSkyboxSettings settings;
  settings.setEnvironmentalLightingEnabled( false );
  settings.setEnvironmentalLightStrength( 2.5 );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"skybox"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  QgsSkyboxSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  QVERIFY( !loaded.environmentalLightingEnabled() );
  QCOMPARE( loaded.environmentalLightStrength(), 2.5 );
}

void TestQgsSkyboxSettings::readXmlSanitizesLightStrength()
{
  const QgsReadWriteContext context;
  const auto load = [&context]( const QString &value ) -> QgsSkyboxSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"skybox"_s );
    element.setAttribute( u"environment-light-strength"_s, value );
    QgsSkyboxSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  // whatever the attribute parser makes of "nan"/"inf", the stored strength
  // must stay finite; a plainly negative value is rejected outright
  QVERIFY( std::isfinite( load( u"nan"_s ).environmentalLightStrength() ) );
  QVERIFY( std::isfinite( load( u"inf"_s ).environmentalLightStrength() ) );
  QCOMPARE( load( u"-4"_s ).environmentalLightStrength(), 1.0 );

  // valid strengths are preserved
  QCOMPARE( load( u"0"_s ).environmentalLightStrength(), 0.0 );
  QCOMPARE( load( u"3.5"_s ).environmentalLightStrength(), 3.5 );
}

QGSTEST_MAIN( TestQgsSkyboxSettings )
#include "testqgsskyboxsettings.moc"
