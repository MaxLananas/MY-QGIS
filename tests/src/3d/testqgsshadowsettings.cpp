/***************************************************************************
  testqgsshadowsettings.cpp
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
#include "qgsshadowsettings.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsShadowSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsShadowSettings()
      : QgsTest( u"Shadow Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesBias();
};

void TestQgsShadowSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsShadowSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsShadowSettings::defaults()
{
  const QgsShadowSettings settings;
  QCOMPARE( settings.shadowBias(), 0.00001 );
}

void TestQgsShadowSettings::xmlRoundTrip()
{
  QgsShadowSettings settings;
  settings.setShadowBias( 0.0025 );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"shadows"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  QgsShadowSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  // the read path converts through float: compare at float precision
  QCOMPARE( static_cast<float>( loaded.shadowBias() ), 0.0025f );
}

void TestQgsShadowSettings::readXmlSanitizesBias()
{
  const QgsReadWriteContext context;
  const auto load = [&context]( const QString &value ) -> QgsShadowSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"shadows"_s );
    element.setAttribute( u"shadow-bias"_s, value );
    QgsShadowSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  // a non-finite bias would break the depth comparison for every fragment;
  // whatever the parser makes of the input, the stored bias stays finite
  QVERIFY( std::isfinite( load( u"nan"_s ).shadowBias() ) );
  QVERIFY( std::isfinite( load( u"inf"_s ).shadowBias() ) );

  // valid values are preserved, including zero
  QCOMPARE( static_cast<float>( load( u"0.0025"_s ).shadowBias() ), 0.0025f );
  QCOMPARE( load( u"0"_s ).shadowBias(), 0.0 );
}

QGSTEST_MAIN( TestQgsShadowSettings )
#include "testqgsshadowsettings.moc"
