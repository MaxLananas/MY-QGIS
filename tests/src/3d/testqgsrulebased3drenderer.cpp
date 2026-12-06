/***************************************************************************
  testqgsrulebased3drenderer.cpp
  ------------------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgs3drendercontext.h"
#include "qgsabstract3dsymbol.h"
#include "qgsbox3d.h"
#include "qgsfeature.h"
#include "qgsrulebased3drenderer.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QString>

using namespace Qt::StringLiterals;

//! Symbol whose type has no registered handler factory
class QgsUnknownType3DSymbol : public QgsAbstract3DSymbol
{
  public:
    QString type() const override { return u"unknown-handler-test-type"_s; }
    QgsAbstract3DSymbol *clone() const override { return new QgsUnknownType3DSymbol(); }
    void writeXml( QDomElement &, const QgsReadWriteContext & ) const override {}
    void readXml( const QDomElement &, const QgsReadWriteContext & ) override {}
    void setMaterialSettings( QgsAbstractMaterialSettings * ) override {}
};

class TestQgsRuleBased3DRenderer : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsRuleBased3DRenderer()
      : QgsTest( u"Rule Based 3D Renderer"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void missingHandlersAreSkipped();
};

void TestQgsRuleBased3DRenderer::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsRuleBased3DRenderer::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsRuleBased3DRenderer::missingHandlersAreSkipped()
{
  QgsRuleBased3DRenderer::Rule *root = new QgsRuleBased3DRenderer::Rule( nullptr );
  QgsRuleBased3DRenderer::Rule *rule = new QgsRuleBased3DRenderer::Rule( new QgsUnknownType3DSymbol(), QString(), QString() );
  root->appendChild( rule );
  QgsRuleBased3DRenderer renderer( root );

  // the symbol type has no handler factory, so no entry is registered
  QgsRuleBased3DRenderer::RuleToHandlerMap handlers;
  rule->createHandlers( nullptr, handlers );
  QVERIFY( !handlers.contains( rule ) );

  // prepare() and registerFeature() must cope with the missing handler
  // instead of dereferencing a null pointer
  Qgs3DRenderContext context;
  QSet<QString> attributeNames;
  rule->prepare( context, attributeNames, QgsBox3D(), handlers );
  QVERIFY( !handlers.contains( rule ) );

  Qgs3DRenderContext featureContext;
  QgsFeature feature;
  const QgsRuleBased3DRenderer::Rule::RegisterResult result = rule->registerFeature( feature, featureContext, handlers );
  QVERIFY( result == QgsRuleBased3DRenderer::Rule::Filtered || result == QgsRuleBased3DRenderer::Rule::Registered );
  QVERIFY( !handlers.contains( rule ) );

  // copying a default-constructed render context must not crash either
  Qgs3DRenderContext copied( context );
  Qgs3DRenderContext assigned;
  assigned = context;
  QVERIFY( &copied != &context );
  QVERIFY( &assigned != &context );
}

QGSTEST_MAIN( TestQgsRuleBased3DRenderer )
#include "testqgsrulebased3drenderer.moc"
