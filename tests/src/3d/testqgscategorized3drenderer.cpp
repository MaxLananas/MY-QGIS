/***************************************************************************
  testqgscategorized3drenderer.cpp
  ------------------------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <memory>

#include "qgs3dsymbolutils.h"
#include "qgscategorized3drenderer.h"
#include "qgscolorrampimpl.h"
#include "qgsphongmaterialsettings.h"
#include "qgspoint3dsymbol.h"
#include "qgsreadwritecontext.h"
#include "qgstest.h"
#include "qgsvariantutils.h"
#include "qgsvectorlayer.h"
#include "qgsxmlutils.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

namespace
{
  QgsPoint3DSymbol *makePointSymbol( const QColor &diffuse )
  {
    auto *symbol = new QgsPoint3DSymbol();
    auto *phong = new QgsPhongMaterialSettings();
    phong->setDiffuse( diffuse );
    symbol->setMaterialSettings( phong );
    return symbol;
  }

  QColor phongDiffuse( QgsAbstract3DSymbol *symbol )
  {
    auto *phong = dynamic_cast<QgsPhongMaterialSettings *>( symbol->materialSettings() );
    return phong ? phong->diffuse() : QColor();
  }

  QDomElement writeRenderer( const QgsCategorized3DRenderer &renderer, QDomDocument &doc )
  {
    QDomElement root = doc.createElement( u"renderer3d"_s );
    doc.appendChild( root );
    renderer.writeXml( root, QgsReadWriteContext() );
    return root;
  }
} // namespace

class TestQgsCategorized3DRenderer : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsCategorized3DRenderer()
      : QgsTest( u"Categorized 3D Renderer"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void categoryMutationGuards();
    void sortByValueKeepsOrderForEqualValues();
    void colorRampAppliesToSingleCategory();
    void colorRampNullRampIsSafe();
    void xmlRoundTrip();
    void readXmlDefaultsRenderStateToVisible();
    void readXmlReplacesExistingCategories();
    void writeXmlToleratesMissingSymbol();
    void createCategoriesSkipsNullValues();
    void cloneIsIndependent();
};

void TestQgsCategorized3DRenderer::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsCategorized3DRenderer::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsCategorized3DRenderer::categoryMutationGuards()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 1, 2, 3 ) ), true ) );
  categories.append( Qgs3DRendererCategory( 2, makePointSymbol( QColor( 4, 5, 6 ) ), true ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  QVERIFY( !renderer.updateCategoryValue( -1, 9 ) );
  QVERIFY( !renderer.updateCategoryValue( 2, 9 ) );
  QVERIFY( renderer.updateCategoryValue( 0, 7 ) );
  QCOMPARE( renderer.categories().at( 0 ).value().toInt(), 7 );

  std::unique_ptr<QgsAbstract3DSymbol> probe( makePointSymbol( QColor() ) );
  QVERIFY( !renderer.updateCategorySymbol( -1, probe.get() ) );
  QVERIFY( !renderer.updateCategorySymbol( 2, probe.get() ) );
  QVERIFY( renderer.updateCategorySymbol( 1, makePointSymbol( QColor( 9, 9, 9 ) ) ) );
  QCOMPARE( renderer.categories().at( 1 ).symbol()->type(), u"point"_s );

  QVERIFY( !renderer.updateCategoryRenderState( -1, false ) );
  QVERIFY( !renderer.updateCategoryRenderState( 2, false ) );
  QVERIFY( renderer.updateCategoryRenderState( 1, false ) );
  QVERIFY( !renderer.categories().at( 1 ).renderState() );

  QVERIFY( renderer.moveCategory( 0, 1 ) );
  QCOMPARE( renderer.categories().at( 0 ).value().toInt(), 2 );
  QVERIFY( !renderer.moveCategory( -1, 0 ) );
  QVERIFY( !renderer.moveCategory( 0, 4 ) );
  QVERIFY( !renderer.moveCategory( 1, -1 ) );

  QVERIFY( !renderer.deleteCategory( -1 ) );
  QVERIFY( !renderer.deleteCategory( 5 ) );
  QVERIFY( renderer.deleteCategory( 1 ) );
  QCOMPARE( renderer.categories().size(), 1 );
}

void TestQgsCategorized3DRenderer::sortByValueKeepsOrderForEqualValues()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 3, nullptr, true ) );
  categories.append( Qgs3DRendererCategory( 1, nullptr, true ) );
  categories.append( Qgs3DRendererCategory( 2, nullptr, true ) );
  categories.append( Qgs3DRendererCategory( 1, nullptr, true ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  // Equal values must not violate the strict weak ordering in either direction
  renderer.sortByValue( Qt::AscendingOrder );
  QList<int> ascending;
  for ( const Qgs3DRendererCategory &cat : renderer.categories() )
    ascending << cat.value().toInt();
  QCOMPARE( ascending, QList<int>() << 1 << 1 << 2 << 3 );

  renderer.sortByValue( Qt::DescendingOrder );
  QList<int> descending;
  for ( const Qgs3DRendererCategory &cat : renderer.categories() )
    descending << cat.value().toInt();
  QCOMPARE( descending, QList<int>() << 3 << 2 << 1 << 1 );

  // sorting again must stay stable in content
  renderer.sortByValue( Qt::AscendingOrder );
  QCOMPARE( renderer.categories().size(), 4 );
  QCOMPARE( renderer.categories().at( 0 ).value().toInt(), 1 );
  QCOMPARE( renderer.categories().at( 3 ).value().toInt(), 3 );
}

void TestQgsCategorized3DRenderer::colorRampAppliesToSingleCategory()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 0, 0, 0 ) ), true ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  QgsGradientColorRamp ramp( QColor( 200, 50, 30 ), QColor( 10, 20, 200 ) );
  renderer.updateColorRamp( &ramp );
  QVERIFY( renderer.sourceColorRamp() );

  // A single category maps to the start of the ramp: the applied base color
  // must match a reference application of ramp.color( 0 ) — not a NaN position.
  QgsPoint3DSymbol reference;
  {
    QgsPhongMaterialSettings phong;
    reference.setMaterialSettings( phong.clone() );
  }
  QVERIFY( Qgs3DSymbolUtils::setVectorSymbolBaseColor( &reference, ramp.color( 0.0 ) ) );

  const QColor applied = phongDiffuse( renderer.categories().at( 0 ).symbol() );
  const QColor expected = phongDiffuse( &reference );
  QVERIFY( applied.isValid() );
  QCOMPARE( applied, expected );
}

void TestQgsCategorized3DRenderer::colorRampNullRampIsSafe()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 10, 10, 10 ) ), true ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  renderer.updateColorRamp( nullptr );
  QVERIFY( !renderer.sourceColorRamp() );
  QVERIFY( renderer.categories().at( 0 ).symbol() );
}

void TestQgsCategorized3DRenderer::xmlRoundTrip()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 20, 40, 60 ) ), true ) );
  categories.append( Qgs3DRendererCategory( u"b"_s, makePointSymbol( QColor( 80, 90, 100 ) ), false ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );
  renderer.setSourceSymbol( makePointSymbol( QColor( 11, 22, 33 ) ) );
  renderer.setSourceColorRamp( new QgsGradientColorRamp( QColor( 1, 2, 3 ), QColor( 4, 5, 6 ) ) );

  QDomDocument doc;
  const QDomElement root = writeRenderer( renderer, doc );

  QgsCategorized3DRenderer loaded;
  loaded.readXml( root, QgsReadWriteContext() );

  QCOMPARE( loaded.classAttribute(), u"cls"_s );
  QCOMPARE( loaded.categories().size(), 2 );
  QCOMPARE( loaded.categories().at( 0 ).value().toInt(), 1 );
  QVERIFY( loaded.categories().at( 0 ).renderState() );
  QCOMPARE( loaded.categories().at( 1 ).value().toString(), u"b"_s );
  QVERIFY( !loaded.categories().at( 1 ).renderState() );

  QVERIFY( loaded.categories().at( 0 ).symbol() );
  QCOMPARE( loaded.categories().at( 0 ).symbol()->type(), u"point"_s );
  QCOMPARE( phongDiffuse( loaded.categories().at( 0 ).symbol() ), QColor( 20, 40, 60 ) );
  QCOMPARE( phongDiffuse( loaded.categories().at( 1 ).symbol() ), QColor( 80, 90, 100 ) );

  QVERIFY( loaded.sourceSymbol() );
  QCOMPARE( phongDiffuse( loaded.sourceSymbol() ), QColor( 11, 22, 33 ) );
  QVERIFY( loaded.sourceColorRamp() );
  QCOMPARE( loaded.sourceColorRamp()->color( 0.0 ), QColor( 1, 2, 3 ) );
  QCOMPARE( loaded.sourceColorRamp()->color( 1.0 ), QColor( 4, 5, 6 ) );
}

void TestQgsCategorized3DRenderer::readXmlDefaultsRenderStateToVisible()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 1, 1, 1 ) ), false ) );
  const QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  QDomDocument doc;
  QDomElement root = writeRenderer( renderer, doc );

  // simulate an external file that does not write the render flag
  QDomElement cat = root.firstChildElement( u"categories"_s ).firstChildElement( u"category"_s );
  QVERIFY( !cat.isNull() );
  cat.removeAttribute( u"render"_s );

  QgsCategorized3DRenderer loaded;
  loaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( loaded.categories().size(), 1 );
  QVERIFY( loaded.categories().at( 0 ).renderState() );
}

void TestQgsCategorized3DRenderer::readXmlReplacesExistingCategories()
{
  Qgs3DCategoryList existing;
  existing.append( Qgs3DRendererCategory( 100, makePointSymbol( QColor() ), true ) );
  existing.append( Qgs3DRendererCategory( 200, makePointSymbol( QColor() ), true ) );
  existing.append( Qgs3DRendererCategory( 300, makePointSymbol( QColor() ), true ) );
  QgsCategorized3DRenderer loaded( u"old"_s, existing );

  Qgs3DCategoryList fresh;
  fresh.append( Qgs3DRendererCategory( 5, makePointSymbol( QColor() ), true ) );
  const QgsCategorized3DRenderer source( u"new"_s, fresh );

  QDomDocument doc;
  const QDomElement root = writeRenderer( source, doc );
  loaded.readXml( root, QgsReadWriteContext() );

  QCOMPARE( loaded.classAttribute(), u"new"_s );
  QCOMPARE( loaded.categories().size(), 1 );
  QCOMPARE( loaded.categories().at( 0 ).value().toInt(), 5 );
}

void TestQgsCategorized3DRenderer::writeXmlToleratesMissingSymbol()
{
  // a category whose symbol type is unknown loads with a null symbol
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, nullptr, true ) );
  const QgsCategorized3DRenderer renderer( u"cls"_s, categories );

  QDomDocument doc;
  const QDomElement root = writeRenderer( renderer, doc );
  const QDomElement writtenCat = root.firstChildElement( u"categories"_s ).firstChildElement( u"category"_s );
  QVERIFY( !writtenCat.isNull() );
  QVERIFY( writtenCat.firstChildElement( u"symbol"_s ).isNull() );

  QgsCategorized3DRenderer loaded;
  loaded.readXml( root, QgsReadWriteContext() );
  QCOMPARE( loaded.categories().size(), 1 );
  QVERIFY( !loaded.categories().at( 0 ).symbol() );

  // writing the loaded renderer back must not dereference the null symbol
  QDomDocument doc2;
  const QDomElement root2 = writeRenderer( loaded, doc2 );
  QVERIFY( !root2.firstChildElement( u"categories"_s ).isNull() );
}

void TestQgsCategorized3DRenderer::createCategoriesSkipsNullValues()
{
  QgsVectorLayer layer( u"Point?crs=EPSG:4326"_s, u"l"_s, u"memory"_s );
  QVERIFY( layer.isValid() );

  const QVariantList values { 1, QVariant(), 2 };
  QgsPoint3DSymbol symbol;
  {
    QgsPhongMaterialSettings phong;
    symbol.setMaterialSettings( phong.clone() );
  }

  const Qgs3DCategoryList cats = QgsCategorized3DRenderer::createCategories( values, &symbol, &layer, u"cls"_s );
  // two real values plus the trailing null/default category
  QCOMPARE( cats.size(), 3 );
  int nullCount = 0;
  for ( const Qgs3DRendererCategory &cat : cats )
  {
    QVERIFY( cat.symbol() );
    QVERIFY( cat.renderState() );
    if ( QgsVariantUtils::isNull( cat.value() ) )
      ++nullCount;
  }
  QCOMPARE( nullCount, 1 );

  // without an attribute name only the null/default category is produced
  const Qgs3DCategoryList noAttr = QgsCategorized3DRenderer::createCategories( values, &symbol, &layer );
  QCOMPARE( noAttr.size(), 1 );
}

void TestQgsCategorized3DRenderer::cloneIsIndependent()
{
  Qgs3DCategoryList categories;
  categories.append( Qgs3DRendererCategory( 1, makePointSymbol( QColor( 5, 5, 5 ) ), true ) );
  QgsCategorized3DRenderer renderer( u"cls"_s, categories );
  renderer.setSourceSymbol( makePointSymbol( QColor( 6, 6, 6 ) ) );

  std::unique_ptr<QgsCategorized3DRenderer> clone( renderer.clone() );
  QVERIFY( clone );
  QCOMPARE( clone->classAttribute(), u"cls"_s );
  QCOMPARE( clone->categories().size(), 1 );
  QVERIFY( clone->categories().at( 0 ).symbol() != renderer.categories().at( 0 ).symbol() );

  QVERIFY( clone->updateCategoryValue( 0, 42 ) );
  QVERIFY( clone->updateCategoryRenderState( 0, false ) );
  QCOMPARE( renderer.categories().at( 0 ).value().toInt(), 1 );
  QVERIFY( renderer.categories().at( 0 ).renderState() );
}

QGSTEST_MAIN( TestQgsCategorized3DRenderer )
#include "testqgscategorized3drenderer.moc"
