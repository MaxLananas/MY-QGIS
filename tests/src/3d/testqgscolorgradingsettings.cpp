/***************************************************************************
  testqgscolorgradingsettings.cpp
  -------------------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgscolorgradingsettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>
#include <QStringList>

using namespace Qt::StringLiterals;

class TestQgsColorGradingSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsColorGradingSettings()
      : QgsTest( u"Color Grading Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesExposure();
};

void TestQgsColorGradingSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsColorGradingSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsColorGradingSettings::defaults()
{
  const QgsColorGradingSettings settings;
  QCOMPARE( settings.exposureAdjustment(), 0.0 );
  QCOMPARE( settings.toneMapping(), Qgis::ToneMappingMethod::Clamp );
}

void TestQgsColorGradingSettings::xmlRoundTrip()
{
  QgsColorGradingSettings settings;
  settings.setExposureAdjustment( 1.5 );
  settings.setToneMapping( Qgis::ToneMappingMethod::Aces );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"color-grading"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  QgsColorGradingSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  QCOMPARE( loaded.exposureAdjustment(), 1.5 );
  QCOMPARE( loaded.toneMapping(), Qgis::ToneMappingMethod::Aces );
}

void TestQgsColorGradingSettings::readXmlSanitizesExposure()
{
  const QgsReadWriteContext context;
  const auto load = [&context]( const QString &value ) -> QgsColorGradingSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"color-grading"_s );
    element.setAttribute( u"exposure"_s, value );
    QgsColorGradingSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  QCOMPARE( load( u"nan"_s ).exposureAdjustment(), 0.0 );
  QCOMPARE( load( u"inf"_s ).exposureAdjustment(), 0.0 );
  QCOMPARE( load( u"-inf"_s ).exposureAdjustment(), 0.0 );

  // valid exposures are preserved, including negative ones
  QCOMPARE( load( u"-2.5"_s ).exposureAdjustment(), -2.5 );
  QCOMPARE( load( u"0.75"_s ).exposureAdjustment(), 0.75 );
}

QGSTEST_MAIN( TestQgsColorGradingSettings )
#include "testqgscolorgradingsettings.moc"
