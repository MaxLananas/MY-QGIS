/***************************************************************************
  testqgschunknode.cpp
  --------------------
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

#include "qgsbox3d.h"
#include "qgschunkedentity.h"
#include "qgschunklist_p.h"
#include "qgschunkloader.h"
#include "qgschunknode.h"
#include "qgstest.h"

#include <QString>
#include <Qt3DCore/QEntity>

using namespace Qt::StringLiterals;

namespace
{
  //! Minimal concrete loader so the quadtree child creation can be exercised
  class TestQuadtreeChunkLoader : public QgsQuadtreeChunkLoader
  {
    public:
      QFuture<QgsChunkLoaderResult> loadChunk( QgsChunkNode * ) override { return QtFuture::makeReadyValueFuture( QgsChunkLoaderResult::sEmpty ); }
  };
} // namespace

class TestQgsChunkNode : public QObject
{
    Q_OBJECT

  private slots:
    void nodeIdTextAndEquality();
    void hierarchyAndDescendants();
    void residencyAndStateTransitions();
    void quadtreeDepthIsBounded();
};

void TestQgsChunkNode::nodeIdTextAndEquality()
{
  const QgsChunkNodeId quad( 2, 3, 4 ); // quadtree ids keep z = -1
  QCOMPARE( quad.text(), u"2/3/4"_s );

  const QgsChunkNodeId oct( 1, 2, 3, 4 );
  QCOMPARE( oct.text(), u"1/2/3/4"_s );

  const QgsChunkNodeId unique( 42LL );
  QCOMPARE( unique.text(), u"42"_s );

  QVERIFY( quad == QgsChunkNodeId( 2, 3, 4 ) );
  QVERIFY( quad != oct );
  QVERIFY( unique == QgsChunkNodeId( 42LL ) );
  QVERIFY( unique != QgsChunkNodeId( 43LL ) );

  // unique-ID nodes never compare equal to coordinate nodes
  QVERIFY( !( unique == oct ) );
  QVERIFY( !( quad == unique ) );
}

void TestQgsChunkNode::hierarchyAndDescendants()
{
  QgsChunkNode root( QgsChunkNodeId( 0, 0, 0 ), QgsBox3D( 0, 0, 0, 10, 10, 10 ), 1.0f );
  QCOMPARE( root.level(), 0 );
  QCOMPARE( root.childCount(), 0 ); // not populated yet, not -1
  QVERIFY( !root.hasChildrenPopulated() );

  // descendants() includes the node itself
  QCOMPARE( root.descendants().size(), 1 );
  QVERIFY( root.descendants().contains( &root ) );

  auto *childA = new QgsChunkNode( QgsChunkNodeId( 1, 0, 0 ), QgsBox3D( 0, 0, 0, 5, 5, 5 ), 0.5f, &root );
  auto *childB = new QgsChunkNode( QgsChunkNodeId( 1, 1, 0 ), QgsBox3D( 5, 0, 0, 10, 5, 5 ), 0.5f, &root );
  root.populateChildren( { childA, childB } );

  QVERIFY( root.hasChildrenPopulated() );
  QCOMPARE( root.childCount(), 2 );
  QCOMPARE( childA->level(), 1 );
  QCOMPARE( childB->parent(), &root );

  const QList<QgsChunkNode *> all = root.descendants();
  QCOMPARE( all.size(), 3 );
  QVERIFY( all.contains( &root ) );
  QVERIFY( all.contains( childA ) );
  QVERIFY( all.contains( childB ) );
}

void TestQgsChunkNode::residencyAndStateTransitions()
{
  QgsChunkNode root( QgsChunkNodeId( 0, 0, 0 ), QgsBox3D( 0, 0, 0, 10, 10, 10 ), 1.0f );
  auto *child = new QgsChunkNode( QgsChunkNodeId( 1, 0, 0 ), QgsBox3D( 0, 0, 0, 5, 5, 5 ), 0.5f, &root );
  root.populateChildren( { child } );

  // child has data but no entity yet
  QVERIFY( !root.allChildChunksResident() );

  // load cycle: the queue hands the entry over when the job starts
  auto *loadEntry = new QgsChunkListEntry( child );
  child->setQueuedForLoad( loadEntry );
  QCOMPARE( child->state(), QgsChunkNode::QueuedForLoad );
  QCOMPARE( child->loaderQueueEntry(), loadEntry );

  QgsChunkQueueJob job { child, QgsChunkQueueJob::Type::Load, {} };
  child->setLoading( job );
  QCOMPARE( child->state(), QgsChunkNode::Loading );
  QCOMPARE( child->loaderQueueEntry(), nullptr );
  delete loadEntry; // normally dropped by the loader queue when the job starts

  auto *entity = new Qt3DCore::QEntity;
  child->setLoaded( entity );
  QCOMPARE( child->state(), QgsChunkNode::Loaded );
  QCOMPARE( child->entity(), entity );
  QVERIFY( child->replacementQueueEntry() != nullptr );
  QVERIFY( root.allChildChunksResident() );

  // update cycle
  auto *updateEntry = new QgsChunkListEntry( child );
  child->setQueuedForUpdate( updateEntry );
  QCOMPARE( child->state(), QgsChunkNode::QueuedForUpdate );
  child->setUpdating( job );
  QCOMPARE( child->state(), QgsChunkNode::Updating );
  child->setUpdated();
  QCOMPARE( child->state(), QgsChunkNode::Loaded );
  delete updateEntry; // normally dropped by the update queue when the job starts

  // cancel path back to skeleton
  auto *cancelEntry = new QgsChunkListEntry( child );
  child->unloadChunk(); // Loaded -> Skeleton first, then re-queue
  QCOMPARE( child->state(), QgsChunkNode::Skeleton );
  QVERIFY( child->entity() == nullptr );
  QVERIFY( child->replacementQueueEntry() == nullptr );
  child->setQueuedForLoad( cancelEntry );
  child->cancelQueuedForLoad(); // deletes the entry itself
  QCOMPARE( child->state(), QgsChunkNode::Skeleton );
  QVERIFY( child->loaderQueueEntry() == nullptr );

  // root destructor removes children, which must be plain skeletons here
}

void TestQgsChunkNode::quadtreeDepthIsBounded()
{
  TestQuadtreeChunkLoader loader;
  loader.setupQuadtree( QgsBox3D( 0, 0, 0, 1, 1, 1 ), 100.0f );

  std::unique_ptr<QgsChunkNode> root( loader.createRootNode() );
  QgsChunkNode *current = root.get();
  int deepest = 0;

  while ( true )
  {
    const QVector<QgsChunkNode *> children = loader.createChildren( current ).result();
    if ( children.isEmpty() )
      break;

    current->populateChildren( children );
    current = children.first();
    deepest = current->tileId().d;

    // child coordinates must never wrap into negative values
    QVERIFY( current->tileId().x >= 0 );
    QVERIFY( current->tileId().y >= 0 );

    if ( deepest >= 31 )
    {
      // depth 31 exists, but it must not split any further
      QVERIFY( loader.createChildren( current ).result().isEmpty() );
      break;
    }
  }

  QCOMPARE( deepest, 31 );
}

QTEST_GUILESS_MAIN( TestQgsChunkNode )
#include "testqgschunknode.moc"
