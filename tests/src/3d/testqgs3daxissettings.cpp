/***************************************************************************
  testqgs3daxissettings.cpp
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

#include "qgs3daxissettings.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>
#include <QStringList>

using namespace Qt::StringLiterals;

class TestQgs3DAxisSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DAxisSettings()
      : QgsTest( u"3D Axis Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void defaults();
    void xmlRoundTrip();
    void readXmlSanitizesValues();
};

void TestQgs3DAxisSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DAxisSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DAxisSettings::defaults()
{
  const Qgs3DAxisSettings settings;
  QCOMPARE( settings.defaultViewportSize(), 40 );
  QCOMPARE( settings.minViewportRatio(), 0.06 );
  QCOMPARE( settings.maxViewportRatio(), 0.5 );
}

void TestQgs3DAxisSettings::xmlRoundTrip()
{
  Qgs3DAxisSettings settings;
  settings.setDefaultViewportSize( 80 );

  QDomDocument doc( u"3d"_s );
  QDomElement element = doc.createElement( u"axis"_s );
  settings.writeXml( element, QgsReadWriteContext() );

  Qgs3DAxisSettings loaded;
  loaded.readXml( element, QgsReadWriteContext() );
  QCOMPARE( loaded.defaultViewportSize(), 80 );
  QCOMPARE( loaded.minViewportRatio(), 0.06 );
  QCOMPARE( loaded.maxViewportRatio(), 0.5 );
}

void TestQgs3DAxisSettings::readXmlSanitizesValues()
{
  const QgsReadWriteContext context;
  const auto load = [&context]( const QString &attributes ) -> Qgs3DAxisSettings {
    QDomDocument doc( u"3d"_s );
    QDomElement element = doc.createElement( u"axis"_s );
    const QStringList parts = attributes.split( u';'_s );
    for ( const QString &part : parts )
    {
      const int split = part.indexOf( u'=' );
      element.setAttribute( part.left( split ), part.mid( split + 1 ) );
    }
    Qgs3DAxisSettings settings;
    settings.readXml( element, context );
    return settings;
  };

  // non-finite ratios and an unusable viewport size keep the defaults
  QCOMPARE( load( u"maxViewportRatio=inf"_s ).maxViewportRatio(), 0.5 );
  QCOMPARE( load( u"minViewportRatio=nan"_s ).minViewportRatio(), 0.06 );
  QCOMPARE( load( u"defaultViewportSize=nan"_s ).defaultViewportSize(), 40 );
  QCOMPARE( load( u"defaultViewportSize=-5"_s ).defaultViewportSize(), 40 );

  // valid values survive, and a minimum above the maximum is still rejected
  const Qgs3DAxisSettings valid = load( u"defaultViewportSize=64;minViewportRatio=0.1;maxViewportRatio=0.75"_s );
  QCOMPARE( valid.defaultViewportSize(), 64 );
  QCOMPARE( valid.minViewportRatio(), 0.1 );
  QCOMPARE( valid.maxViewportRatio(), 0.75 );

  QCOMPARE( load( u"minViewportRatio=0.9;maxViewportRatio=0.5"_s ).minViewportRatio(), 0.06 );
}

QGSTEST_MAIN( TestQgs3DAxisSettings )
#include "testqgs3daxissettings.moc"
