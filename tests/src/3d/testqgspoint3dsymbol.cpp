/***************************************************************************
  testqgspoint3dsymbol.cpp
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

#include <limits>

#include "qgspoint3dsymbol.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsPoint3DSymbol : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsPoint3DSymbol()
      : QgsTest( u"Point 3D Symbol"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void shapePropertyDefaults();
    void shapePropertyRejectsNonPositiveValues();
    void shapePropertyCapsSubdivisionCounts();
    void readXmlShapePropertiesAreSanitized();
};

void TestQgsPoint3DSymbol::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsPoint3DSymbol::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsPoint3DSymbol::shapePropertyDefaults()
{
  QgsPoint3DSymbol symbol;
  symbol.setShape( Qgis::Point3DShape::Sphere );

  // missing properties fall back to the documented defaults
  QCOMPARE( symbol.shapeProperty( u"radius"_s ).toFloat(), 10.0f );
  QCOMPARE( symbol.shapeProperty( u"rings"_s ).toInt(), 16 );
  QCOMPARE( symbol.shapeProperty( u"slices"_s ).toInt(), 16 );

  // valid values are returned unchanged
  QVariantMap properties;
  properties[u"radius"_s] = 7.5f;
  properties[u"rings"_s] = 24;
  properties[u"slices"_s] = 32;
  symbol.setShapeProperties( properties );
  QCOMPARE( symbol.shapeProperty( u"radius"_s ).toFloat(), 7.5f );
  QCOMPARE( symbol.shapeProperty( u"rings"_s ).toInt(), 24 );
  QCOMPARE( symbol.shapeProperty( u"slices"_s ).toInt(), 32 );
}

void TestQgsPoint3DSymbol::shapePropertyRejectsNonPositiveValues()
{
  QgsPoint3DSymbol symbol;
  symbol.setShape( Qgis::Point3DShape::Sphere );

  QVariantMap properties;
  properties[u"radius"_s] = -4.0f;
  properties[u"rings"_s] = -3;
  properties[u"slices"_s] = std::numeric_limits<float>::quiet_NaN();
  symbol.setShapeProperties( properties );

  QCOMPARE( symbol.shapeProperty( u"radius"_s ).toFloat(), 10.0f );
  QCOMPARE( symbol.shapeProperty( u"rings"_s ).toInt(), 16 );
  QCOMPARE( symbol.shapeProperty( u"slices"_s ).toInt(), 16 );

  // the same holds for the other shapes' dimensions
  QgsPoint3DSymbol cylinder;
  cylinder.setShape( Qgis::Point3DShape::Cylinder );
  QVariantMap cylinderProperties;
  cylinderProperties[u"length"_s] = -1.0f;
  cylinder.setShapeProperties( cylinderProperties );
  QCOMPARE( cylinder.shapeProperty( u"length"_s ).toFloat(), 10.0f );

  QgsPoint3DSymbol torus;
  torus.setShape( Qgis::Point3DShape::Torus );
  QVariantMap torusProperties;
  torusProperties[u"radius"_s] = std::numeric_limits<float>::quiet_NaN();
  torusProperties[u"minorRadius"_s] = -0.5f;
  torus.setShapeProperties( torusProperties );
  QCOMPARE( torus.shapeProperty( u"radius"_s ).toFloat(), 10.0f );
  QCOMPARE( torus.shapeProperty( u"minorRadius"_s ).toFloat(), 5.0f );
}

void TestQgsPoint3DSymbol::shapePropertyCapsSubdivisionCounts()
{
  QgsPoint3DSymbol symbol;
  symbol.setShape( Qgis::Point3DShape::Sphere );

  QVariantMap properties;
  properties[u"rings"_s] = 100000;
  properties[u"slices"_s] = 100000;
  symbol.setShapeProperties( properties );

  // subdivision counts are capped so tessellation stays bounded
  QCOMPARE( symbol.shapeProperty( u"rings"_s ).toInt(), 1024 );
  QCOMPARE( symbol.shapeProperty( u"slices"_s ).toInt(), 1024 );
}

void TestQgsPoint3DSymbol::readXmlShapePropertiesAreSanitized()
{
  QDomDocument doc( u"3d"_s );
  QDomElement symbolElem = doc.createElement( u"symbol"_s );
  symbolElem.setAttribute( u"shape"_s, u"sphere"_s );

  QDomElement props = doc.createElement( u"shape-properties"_s );
  QDomElement map = doc.createElement( u"Option"_s );
  map.setAttribute( u"type"_s, u"Map"_s );

  const auto addOption = [&doc, &map]( const QString &name, const QString &type, const QString &value ) {
    QDomElement option = doc.createElement( u"Option"_s );
    option.setAttribute( u"name"_s, name );
    option.setAttribute( u"type"_s, type );
    option.setAttribute( u"value"_s, value );
    map.appendChild( option );
  };
  addOption( u"rings"_s, u"int"_s, u"-9"_s );
  addOption( u"radius"_s, u"double"_s, u"nan"_s );
  props.appendChild( map );
  symbolElem.appendChild( props );

  // stringToMatrix4x4() indexes sixteen tokens unconditionally, so always
  // provide a complete matrix instead of relying on a missing element
  QDomElement transform = doc.createElement( u"transform"_s );
  transform.setAttribute( u"matrix"_s, u"1 0 0 0 0 1 0 0 0 0 1 0 0 0 0 1"_s );
  symbolElem.appendChild( transform );

  QgsPoint3DSymbol loaded;
  loaded.readXml( symbolElem, QgsReadWriteContext() );
  QCOMPARE( loaded.shape(), Qgis::Point3DShape::Sphere );
  QCOMPARE( loaded.shapeProperty( u"rings"_s ).toInt(), 16 );
  QVERIFY( loaded.shapeProperty( u"radius"_s ).toFloat() > 0.0f );
}

QGSTEST_MAIN( TestQgsPoint3DSymbol )
#include "testqgspoint3dsymbol.moc"
