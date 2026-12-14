/***************************************************************************
    qgsraycastresult.cpp
    ---------------------
    begin                : September 2025
    copyright            : (C) 2025 by Stefanos Natsis
    email                : uclaros at gmail dot com
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsraycastresult.h"

#include <algorithm>

#include "qgsmaplayer.h"

QgsRayCastResult::QgsRayCastResult()
{}

bool QgsRayCastResult::isEmpty() const
{
  return !hasLayerHits() && mTerrainResults.isEmpty();
}

bool QgsRayCastResult::hasLayerHits() const
{
  for ( auto it = mLayerResults.constBegin(); it != mLayerResults.constEnd(); ++it )
  {
    if ( !mLayerPointers.value( it.key() ).isNull() )
      return true;
  }
  return false;
}

QList<QgsMapLayer *> QgsRayCastResult::layers() const
{
  QList<QgsMapLayer *> layerList { mLayerResults.keyBegin(), mLayerResults.keyEnd() };

  // Remove any deleted layers, or python won't be happy
  layerList.erase( std::remove_if( layerList.begin(), layerList.end(), [this]( QgsMapLayer *l ) { return mLayerPointers.value( l ).isNull(); } ), layerList.end() );

  return layerList;
}

QList<QgsRayCastHit> QgsRayCastResult::layerHits( QgsMapLayer *layer ) const
{
  // Deleted layers keep a null QPointer, their stale results must not surface
  if ( mLayerPointers.value( layer ).isNull() )
    return {};

  return mLayerResults.value( layer );
}

bool QgsRayCastResult::hasTerrainHits() const
{
  return !mTerrainResults.isEmpty();
}

QList<QgsRayCastHit> QgsRayCastResult::terrainHits() const
{
  return mTerrainResults;
}

QList<QgsRayCastHit> QgsRayCastResult::allHits() const
{
  QList<QgsRayCastHit> result { mTerrainResults.constBegin(), mTerrainResults.constEnd() };

  for ( auto it = mLayerResults.constBegin(); it != mLayerResults.constEnd(); ++it )
  {
    if ( mLayerPointers.value( it.key() ).isNull() )
      continue;

    result.append( { it->constBegin(), it->constEnd() } );
  }

  return result;
}

void QgsRayCastResult::addLayerHits( QgsMapLayer *layer, const QList<QgsRayCastHit> &hits )
{
  if ( !layer || hits.isEmpty() )
    return;

  // Drop results of layers deleted since the last addition, so their keys
  // cannot be confused with a new layer reusing the same address
  pruneDeletedLayers();

  mLayerResults[layer].append( hits );
  mLayerPointers[layer] = layer;
}

void QgsRayCastResult::addTerrainHits( const QList<QgsRayCastHit> &hits )
{
  mTerrainResults.append( hits );
}

void QgsRayCastResult::pruneDeletedLayers()
{
  for ( auto it = mLayerResults.begin(); it != mLayerResults.end(); )
  {
    if ( mLayerPointers.value( it.key() ).isNull() )
    {
      mLayerPointers.remove( it.key() );
      it = mLayerResults.erase( it );
    }
    else
    {
      ++it;
    }
  }
}
