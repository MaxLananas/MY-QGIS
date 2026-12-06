/***************************************************************************
  testqgsambientocclusionsettings.cpp
  -----------------------------------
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

#include "qgsambientocclusionsettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>
#include <QStringList>

using namespace Qt::StringLiterals;

class TestQgsAmbientOcclusionSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsAmbientOcclusionSettings()
      : QgsTest( u"Ambient Occlusion Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesValues();
};

void TestQgsAmbientOcclusionSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsAmbientOcclusionSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsAmbientOcclusionSettings::defaults()
{
  const QgsAmbientOcclusionSettings settings;
  QVERIFY( !settings.isEnabled() );
  QCOMPARE( settings.intensity(), 0.5f );
  QCOMPARE( settings.radius(), 25.0f );
  QCOMPARE( settings.threshold(), 0.5f );
}

void TestQgsAmbientOcclusionSettings::xmlRoundTrip()
{
  QgsAmbientOcclusionSettings settings;
  settings.setEnabled( true );
  settings.setIntensity( 0.8f );
  settings.setRadius( 40.0f );
  settings.setThreshold( 0.25f );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"ao"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  QgsAmbientOcclusionSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  QVERIFY( loaded.isEnabled() );
  QCOMPARE( loaded.intensity(), 0.8f );
  QCOMPARE( loaded.radius(), 40.0f );
  QCOMPARE( loaded.threshold(), 0.25f );
}

void TestQgsAmbientOcclusionSettings::readXmlSanitizesValues()
{
  const QgsReadWriteContext context;
  const auto load = [&context]( const QString &attributes ) -> QgsAmbientOcclusionSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"ao"_s );
    const QStringList parts = attributes.split( u';'_s );
    for ( const QString &part : parts )
    {
      const int split = part.indexOf( u'=' );
      element.setAttribute( part.left( split ), part.mid( split + 1 ) );
    }
    QgsAmbientOcclusionSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  // plainly invalid values are replaced with the defaults
  QCOMPARE( load( u"radius=-3"_s ).radius(), 25.0f );
  QCOMPARE( load( u"intensity=-1"_s ).intensity(), 0.5f );

  // whatever the parser makes of non-finite input, the values stay finite and
  // the radius stays positive so the shader never samples at a negated origin
  QVERIFY( std::isfinite( load( u"radius=nan"_s ).radius() ) );
  QVERIFY( load( u"radius=nan"_s ).radius() > 0.0f );
  QVERIFY( std::isfinite( load( u"intensity=inf"_s ).intensity() ) );
  QVERIFY( std::isfinite( load( u"threshold=nan"_s ).threshold() ) );

  // a valid zero intensity is preserved (it means "no effect")
  QCOMPARE( load( u"intensity=0"_s ).intensity(), 0.0f );
}

QGSTEST_MAIN( TestQgsAmbientOcclusionSettings )
#include "testqgsambientocclusionsettings.moc"
