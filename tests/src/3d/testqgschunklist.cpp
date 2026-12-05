/***************************************************************************
  testqgschunklist.cpp
  -------------------
  Copyright (C) 2026 by MaxLananas
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include <algorithm>
#include <array>
#include <random>

#include "qgschunklist_p.h"
#include "qgstest.h"

class TestQgsChunkList : public QObject
{
    Q_OBJECT

  private slots:
    void insertMiddle();
    void removeAndReinsert();
    void randomOperations();

  private:
    void verifyList( const QgsChunkList &list, const QList<QgsChunkListEntry *> &expected );
};

void TestQgsChunkList::verifyList( const QgsChunkList &list, const QList<QgsChunkListEntry *> &expected )
{
  QCOMPARE( list.count(), expected.size() );
  QCOMPARE( list.isEmpty(), expected.isEmpty() );

  QgsChunkListEntry *entry = list.first();
  QgsChunkListEntry *previous = nullptr;
  for ( QgsChunkListEntry *expectedEntry : expected )
  {
    QCOMPARE( entry, expectedEntry );
    QCOMPARE( entry->prev, previous );
    previous = entry;
    entry = entry->next;
  }
  QVERIFY( !entry );
  QCOMPARE( list.last(), previous );

  entry = list.last();
  QgsChunkListEntry *next = nullptr;
  for ( qsizetype i = expected.size(); i > 0; --i )
  {
    QCOMPARE( entry, expected.at( i - 1 ) );
    QCOMPARE( entry->next, next );
    next = entry;
    entry = entry->prev;
  }
  QVERIFY( !entry );
  QCOMPARE( list.first(), next );
  QCOMPARE( list.trueCount(), list.count() );
}

void TestQgsChunkList::insertMiddle()
{
  QgsChunkList list;
  QgsChunkListEntry first( nullptr ), middle( nullptr ), last( nullptr );
  list.insertLast( &first );
  list.insertLast( &last );
  list.insertEntry( &middle, &last );
  verifyList( list, { &first, &middle, &last } );

  QCOMPARE( list.takeFirst(), &first );
  QCOMPARE( list.takeFirst(), &middle );
  QCOMPARE( list.takeFirst(), &last );
  verifyList( list, {} );
}

void TestQgsChunkList::removeAndReinsert()
{
  QgsChunkList list;
  QgsChunkListEntry first( nullptr ), middle( nullptr ), last( nullptr );
  list.insertLast( &first );
  list.insertLast( &middle );
  list.insertLast( &last );
  list.takeEntry( &middle );
  QVERIFY( !middle.prev );
  QVERIFY( !middle.next );
  verifyList( list, { &first, &last } );

  list.insertEntry( &middle, &last );
  verifyList( list, { &first, &middle, &last } );
  QCOMPARE( list.takeLast(), &last );
  QCOMPARE( list.takeFirst(), &first );
  QCOMPARE( list.takeLast(), &middle );
  verifyList( list, {} );

  list.insertFirst( &last );
  list.insertFirst( &middle );
  list.insertFirst( &first );
  verifyList( list, { &first, &middle, &last } );
}

void TestQgsChunkList::randomOperations()
{
  QgsChunkList list;
  std::array<QgsChunkListEntry, 8> entries = { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr };
  QList<QgsChunkListEntry *> expected;
  std::mt19937 random( 7321 );
  for ( int operation = 0; operation < 10000; ++operation )
  {
    QgsChunkListEntry *entry = &entries[random() % entries.size()];
    const auto it = std::find( expected.begin(), expected.end(), entry );
    if ( it != expected.end() )
    {
      list.takeEntry( entry );
      expected.erase( it );
      QVERIFY( !entry->prev );
      QVERIFY( !entry->next );
    }
    else
    {
      const qsizetype position = random() % ( expected.size() + 1 );
      list.insertEntry( entry, position < expected.size() ? expected.at( position ) : nullptr );
      expected.insert( position, entry );
    }
    verifyList( list, expected );
  }
}

QTEST_APPLESS_MAIN( TestQgsChunkList )
#include "testqgschunklist.moc"
