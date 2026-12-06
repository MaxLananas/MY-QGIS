/***************************************************************************
  testqgsbloomsettings.cpp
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

#include "qgsbloomsettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>
#include <QStringList>

using namespace Qt::StringLiterals;

class TestQgsBloomSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsBloomSettings()
      : QgsTest( u"Bloom Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesValues();
};

void TestQgsBloomSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsBloomSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsBloomSettings::defaults()
{
  const QgsBloomSettings settings;
  QVERIFY( !settings.isEnabled() );
  QCOMPARE( settings.intensity(), 0.05 );
  QCOMPARE( settings.radius(), 0.005 );
}

void TestQgsBloomSettings::xmlRoundTrip()
{
  QgsBloomSettings settings;
  settings.setEnabled( true );
  settings.setIntensity( 0.2 );
  settings.setRadius( 0.01 );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"bloom"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  QgsBloomSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  QVERIFY( loaded.isEnabled() );
  QCOMPARE( loaded.intensity(), 0.2 );
  QCOMPARE( loaded.radius(), 0.01 );
}

void TestQgsBloomSettings::readXmlSanitizesValues()
{
  QgsReadWriteContext context;
  const auto load = [&context]( const QString &attributes ) -> QgsBloomSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"bloom"_s );
    const QStringList parts = attributes.split( u';'_s );
    for ( const QString &part : parts )
    {
      const int split = part.indexOf( u'=' );
      element.setAttribute( part.left( split ), part.mid( split + 1 ) );
    }
    QgsBloomSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  // negative intensity falls back to the default; for NaN/inf the parser may
  // either produce a non-finite value (rejected by the guard) or zero, so only
  // the finiteness of the result is guaranteed
  QCOMPARE( load( u"intensity=-1"_s ).intensity(), 0.05 );
  QVERIFY( std::isfinite( load( u"intensity=nan"_s ).intensity() ) );
  QVERIFY( std::isfinite( load( u"intensity=inf"_s ).intensity() ) );

  // zero or negative radius would produce degenerate shader math
  QCOMPARE( load( u"radius=0"_s ).radius(), 0.005 );
  QCOMPARE( load( u"radius=-3"_s ).radius(), 0.005 );
  QCOMPARE( load( u"radius=nan"_s ).radius(), 0.005 );

  // a valid zero intensity (bloom effectively off) is preserved
  QCOMPARE( load( u"intensity=0"_s ).intensity(), 0.0 );

  // missing attributes keep the defaults
  const QgsBloomSettings empty = load( QString() );
  QCOMPARE( empty.intensity(), 0.05 );
  QCOMPARE( empty.radius(), 0.005 );
}

QGSTEST_MAIN( TestQgsBloomSettings )
#include "testqgsbloomsettings.moc"
