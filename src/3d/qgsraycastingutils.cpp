/***************************************************************************
  qgsraycastingutils_h.cpp
  --------------------------------------
  Date                 : June 2018
  Copyright            : (C) 2018 by Martin Dobias
  Email                : wonder dot sk at gmail dot com
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#include "qgsraycastingutils.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "qgsaabb.h"
#include "qgslogger.h"
#include "qgsray3d.h"

#include <Qt3DCore/QAttribute>
#include <Qt3DCore/QBuffer>
#include <Qt3DCore/QGeometry>
#include <Qt3DRender/QGeometryRenderer>

///@cond PRIVATE


namespace QgsRayCastingUtils
{
  bool rayBoxIntersection( const QgsRay3D &ray, const QgsAABB &nodeBbox )
  {
    // https://tavianator.com/fast-branchless-raybounding-box-intersections/
    // https://tavianator.com/fast-branchless-raybounding-box-intersections-part-2-nans/

    const QVector3D dirInv = ray.directionInversed();

    double boxXMax = nodeBbox.xMax;
    double boxYMax = nodeBbox.yMax;
    double boxZMax = nodeBbox.zMax;

    // intersection() does not like yMin==yMax (excludes borders)
    if ( boxXMax == nodeBbox.xMin )
      boxXMax += 0.1;
    if ( boxYMax == nodeBbox.yMin )
      boxYMax += 0.1;
    if ( boxZMax == nodeBbox.zMin )
      boxZMax += 0.1;


    double t1 = ( nodeBbox.xMin - ray.origin().x() ) * dirInv.x();
    double t2 = ( boxXMax - ray.origin().x() ) * dirInv.x();
    double tmin = std::min( t1, t2 );
    double tmax = std::max( t1, t2 );

    t1 = ( nodeBbox.yMin - ray.origin().y() ) * dirInv.y();
    t2 = ( boxYMax - ray.origin().y() ) * dirInv.y();
    tmin = std::max( tmin, std::min( std::min( t1, t2 ), tmax ) );
    tmax = std::min( tmax, std::max( std::max( t1, t2 ), tmin ) );

    t1 = ( nodeBbox.zMin - ray.origin().z() ) * dirInv.z();
    t2 = ( boxZMax - ray.origin().z() ) * dirInv.z();
    tmin = std::max( tmin, std::min( std::min( t1, t2 ), tmax ) );
    tmax = std::min( tmax, std::max( std::max( t1, t2 ), tmin ) );

    return tmax > std::max( tmin, 0.0 );
  }


  // copied from intersectsSegmentTriangle() from qt3d/src/render/backend/triangleboundingvolume.cpp
  // by KDAB, licensed under the terms of LGPL
  bool rayTriangleIntersection( const QgsRay3D &ray, float maxDist, const QVector3D &a, const QVector3D &b, const QVector3D &c, QVector3D &uvw, float &t )
  {
    // Note: a, b, c in clockwise order
    // RealTime Collision Detection page 192

    const QVector3D ab = b - a;
    const QVector3D ac = c - a;
    const QVector3D qp = ( ray.origin() - ray.point( maxDist ) );

    const QVector3D n = QVector3D::crossProduct( ab, ac );
    const float d = QVector3D::dotProduct( qp, n );

    if ( d <= 0.0f || !std::isfinite( d ) )
      return false;

    const QVector3D ap = ray.origin() - a;
    t = QVector3D::dotProduct( ap, n );

    if ( !std::isfinite( t ) || t < 0.0f || t > d )
      return false;

    const QVector3D e = QVector3D::crossProduct( qp, ap );
    uvw.setY( QVector3D::dotProduct( ac, e ) );

    if ( !std::isfinite( uvw.y() ) || uvw.y() < 0.0f || uvw.y() > d )
      return false;

    uvw.setZ( -QVector3D::dotProduct( ab, e ) );

    if ( !std::isfinite( uvw.z() ) || uvw.z() < 0.0f || uvw.y() + uvw.z() > d )
      return false;

    const float ood = 1.0f / d;
    t *= ood;
    uvw.setY( uvw.y() * ood );
    uvw.setZ( uvw.z() * ood );
    uvw.setX( 1.0f - uvw.y() - uvw.z() );

    return true;
  }

  // Validate the last element using division, so hostile counts/strides cannot
  // overflow an offset calculation before it has been checked against the buffer.
  static bool bufferRangeIsValid( qsizetype size, quint64 offset, quint64 stride, quint64 elementSize, quint64 count )
  {
    const quint64 bufferSize = static_cast<quint64>( size );
    return count > 0 && stride >= elementSize && offset <= bufferSize && elementSize <= bufferSize - offset && count - 1 <= ( bufferSize - offset - elementSize ) / stride;
  }

  bool rayMeshIntersection( Qt3DRender::QGeometryRenderer *geometryRenderer, const QgsRay3D &r, float maxDist, const QMatrix4x4 &worldTransform, QVector3D &intPt, int &triangleIndex )
  {
    if ( !geometryRenderer || !geometryRenderer->geometry() )
      return false;

    if ( geometryRenderer->primitiveType() != Qt3DRender::QGeometryRenderer::Triangles )
    {
      QgsDebugError( QString( "Unsupported primitive type for intersection: " ).arg( geometryRenderer->primitiveType() ) );
      return false;
    }
    if ( geometryRenderer->instanceCount() != 1
         || geometryRenderer->indexOffset() != 0
         || geometryRenderer->indexBufferByteOffset() != 0
         || geometryRenderer->firstVertex() != 0
         || geometryRenderer->firstInstance() != 0 )
    {
      QgsDebugError( QString( "Unsupported geometry renderer for intersection." ) );
      return false;
    }

    Qt3DCore::QGeometry *geometry = geometryRenderer->geometry();

    Qt3DCore::QAttribute *positionAttr = nullptr;
    Qt3DCore::QAttribute *indexAttr = nullptr;
    for ( Qt3DCore::QAttribute *attr : geometry->attributes() )
    {
      if ( !attr )
        continue;
      if ( attr->name() == Qt3DCore::QAttribute::defaultPositionAttributeName() )
      {
        positionAttr = attr;
      }
      else if ( attr->attributeType() == Qt3DCore::QAttribute::IndexAttribute )
      {
        indexAttr = attr;
      }
    }

    if ( !positionAttr || !positionAttr->buffer() )
    {
      QgsDebugError( "Could not find position attribute!" );
      return false;
    }

    if ( positionAttr->vertexBaseType() != Qt3DCore::QAttribute::Float || positionAttr->vertexSize() != 3 )
    {
      QgsDebugError( QString( "Unsupported position attribute: base type %1, vertex size %2" ).arg( positionAttr->vertexBaseType() ).arg( positionAttr->vertexSize() ) );
      return false;
    }

    const QByteArray vertexBuf = positionAttr->buffer()->data();
    constexpr qsizetype positionSize = 3 * sizeof( float );
    const qsizetype vertexByteStride = positionAttr->byteStride() == 0 ? positionSize : positionAttr->byteStride();
    if ( !bufferRangeIsValid( vertexBuf.size(), positionAttr->byteOffset(), vertexByteStride, positionSize, positionAttr->count() ) )
      return false;
    const char *vertexPtr = vertexBuf.constData() + positionAttr->byteOffset();

    // Keep the byte array alive throughout the reads and use memcpy below:
    // Qt3D offsets do not necessarily satisfy the alignment of float/ushort/uint.
    QByteArray indexBuf;
    const char *indexPtr = nullptr;
    qsizetype indexSize = 0;
    int indexType = Qt3DCore::QAttribute::UnsignedInt;
    if ( indexAttr )
    {
      if ( !indexAttr->buffer() || indexAttr->byteStride() != 0 || indexAttr->vertexSize() != 1 )
      {
        QgsDebugError( QString( "Unsupported index attribute: stride %1, vertex size %2" ).arg( indexAttr->byteStride() ).arg( indexAttr->vertexSize() ) );
        return false;
      }
      indexType = indexAttr->vertexBaseType();
      switch ( indexType )
      {
        case Qt3DCore::QAttribute::UnsignedByte:
          indexSize = sizeof( uchar );
          break;
        case Qt3DCore::QAttribute::UnsignedShort:
          indexSize = sizeof( ushort );
          break;
        case Qt3DCore::QAttribute::UnsignedInt:
          indexSize = sizeof( uint );
          break;
        default:
          QgsDebugError( QString( "Unsupported index attribute: base type %1" ).arg( indexType ) );
          return false;
      }
      indexBuf = indexAttr->buffer()->data();
      if ( !bufferRangeIsValid( indexBuf.size(), indexAttr->byteOffset(), indexSize, indexSize, indexAttr->count() ) )
        return false;
      indexPtr = indexBuf.constData() + indexAttr->byteOffset();
    }

    qsizetype vertexCount = geometryRenderer->vertexCount();
    if ( vertexCount < 0 )
      return false;
    if ( vertexCount == 0 )
      vertexCount = indexAttr ? indexAttr->count() : positionAttr->count();
    if ( static_cast<quint64>( vertexCount ) > ( indexAttr ? indexAttr->count() : positionAttr->count() ) )
      return false;

    const auto readIndex = [&]( qsizetype index ) -> uint {
      const char *ptr = indexPtr + index * indexSize;
      switch ( indexType )
      {
        case Qt3DCore::QAttribute::UnsignedByte:
          return static_cast<uchar>( *ptr );
        case Qt3DCore::QAttribute::UnsignedShort:
        {
          ushort value;
          std::memcpy( &value, ptr, sizeof( value ) );
          return value;
        }
        default:
        {
          uint value;
          std::memcpy( &value, ptr, sizeof( value ) );
          return value;
        }
      }
    };
    const auto readVertex = [&]( uint index ) -> QVector3D {
      float coordinates[3];
      std::memcpy( coordinates, vertexPtr + static_cast<qsizetype>( index ) * vertexByteStride, sizeof( coordinates ) );
      return QVector3D( coordinates[0], coordinates[1], coordinates[2] );
    };

    QVector3D intersectionPt, minIntersectionPt;
    float minDistance = -1;

    for ( qsizetype i = 0; i + 2 < vertexCount; i += 3 )
    {
      const uint v0index = indexAttr ? readIndex( i ) : static_cast<uint>( i );
      const uint v1index = indexAttr ? readIndex( i + 1 ) : static_cast<uint>( i + 1 );
      const uint v2index = indexAttr ? readIndex( i + 2 ) : static_cast<uint>( i + 2 );
      if ( v0index >= positionAttr->count() || v1index >= positionAttr->count() || v2index >= positionAttr->count() )
        continue;

      const QVector3D a = readVertex( v0index );
      const QVector3D b = readVertex( v1index );
      const QVector3D c = readVertex( v2index );

      // Currently the worldTransform only has vertical offset, so this could be optimized by applying the transform
      // to the ray and the resulting intersecting point instead of all triangles
      // Need to check for potential performance gains.
      const QVector3D tA = worldTransform * a;
      const QVector3D tB = worldTransform * b;
      const QVector3D tC = worldTransform * c;

      QVector3D uvw;
      float t = 0;

      // We're testing both triangle orientations here and ignoring the culling mode.
      // We should probably respect the culling mode used for the entity and perform a
      // single test using the properly oriented triangle.
      if ( QgsRayCastingUtils::rayTriangleIntersection( r, maxDist, tA, tB, tC, uvw, t ) || QgsRayCastingUtils::rayTriangleIntersection( r, maxDist, tA, tC, tB, uvw, t ) )
      {
        intersectionPt = r.point( t * maxDist );
        const float distance = r.projectedDistance( intersectionPt );

        // we only want the first intersection of the ray with the mesh (closest to the ray origin)
        if ( minDistance == -1 || distance < minDistance )
        {
          triangleIndex = static_cast<int>( i / 3 );
          minDistance = distance;
          minIntersectionPt = intersectionPt;
        }
      }
    }

    if ( minDistance != -1 )
    {
      intPt = minIntersectionPt;
      return true;
    }
    else
      return false;
  }
} // namespace QgsRayCastingUtils


/// @endcond
