/***************************************************************************
  testqgs3dgeometrysymbols.cpp
  ----------------------------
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

#include "qgsline3dsymbol.h"
#include "qgspolygon3dsymbol.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgs3DGeometrySymbols : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DGeometrySymbols()
      : QgsTest( u"3D Geometry Symbols"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void lineSymbolReadXmlSanitizesValues();
    void polygonSymbolReadXmlSanitizesValues();
};

void TestQgs3DGeometrySymbols::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DGeometrySymbols::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DGeometrySymbols::lineSymbolReadXmlSanitizesValues()
{
  const QgsReadWriteContext context;

  // valid values survive
  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"symbol"_s );
  QDomElement data = doc.createElement( u"data"_s );
  data.setAttribute( u"offset"_s, u"-2.5"_s );
  data.setAttribute( u"extrusion-height"_s, u"12"_s );
  data.setAttribute( u"width"_s, u"3"_s );
  elem.appendChild( data );

  QgsLine3DSymbol valid;
  valid.readXml( elem, context );
  QCOMPARE( valid.offset(), -2.5f );
  QCOMPARE( valid.extrusionHeight(), 12.0f );
  QCOMPARE( valid.width(), 3.0f );

  // non-finite values become the same values a missing attribute would give
  QDomElement hostile = doc.createElement( u"symbol"_s );
  QDomElement hostileData = doc.createElement( u"data"_s );
  hostileData.setAttribute( u"offset"_s, u"nan"_s );
  hostileData.setAttribute( u"extrusion-height"_s, u"inf"_s );
  hostileData.setAttribute( u"width"_s, u"nan"_s );
  hostile.appendChild( hostileData );

  QgsLine3DSymbol sanitized;
  sanitized.readXml( hostile, context );
  QVERIFY( std::isfinite( sanitized.offset() ) );
  QVERIFY( std::isfinite( sanitized.extrusionHeight() ) );
  QVERIFY( std::isfinite( sanitized.width() ) );
}

void TestQgs3DGeometrySymbols::polygonSymbolReadXmlSanitizesValues()
{
  const QgsReadWriteContext context;

  QDomDocument doc( u"3d"_s );
  QDomElement elem = doc.createElement( u"symbol"_s );
  QDomElement data = doc.createElement( u"data"_s );
  data.setAttribute( u"offset"_s, u"1.5"_s );
  data.setAttribute( u"extrusion-height"_s, u"8"_s );
  elem.appendChild( data );
  QDomElement edges = doc.createElement( u"edges"_s );
  edges.setAttribute( u"enabled"_s, u"1"_s );
  edges.setAttribute( u"width"_s, u"2"_s );
  elem.appendChild( edges );

  QgsPolygon3DSymbol valid;
  valid.readXml( elem, context );
  QCOMPARE( valid.offset(), 1.5f );
  QCOMPARE( valid.extrusionHeight(), 8.0f );
  QCOMPARE( valid.edgeWidth(), 2.0f );

  QDomElement hostile = doc.createElement( u"symbol"_s );
  QDomElement hostileData = doc.createElement( u"data"_s );
  hostileData.setAttribute( u"offset"_s, u"nan"_s );
  hostileData.setAttribute( u"extrusion-height"_s, u"nan"_s );
  hostile.appendChild( hostileData );
  QDomElement hostileEdges = doc.createElement( u"edges"_s );
  hostileEdges.setAttribute( u"enabled"_s, u"1"_s );
  hostileEdges.setAttribute( u"width"_s, u"inf"_s );
  hostile.appendChild( hostileEdges );

  QgsPolygon3DSymbol sanitized;
  sanitized.readXml( hostile, context );
  QVERIFY( std::isfinite( sanitized.offset() ) );
  QVERIFY( std::isfinite( sanitized.extrusionHeight() ) );
  QVERIFY( std::isfinite( sanitized.edgeWidth() ) );
}

QGSTEST_MAIN( TestQgs3DGeometrySymbols )
#include "testqgs3dgeometrysymbols.moc"
