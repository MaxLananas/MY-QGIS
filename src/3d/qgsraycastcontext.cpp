/***************************************************************************
    qgsraycastcontext.cpp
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

#include "qgsraycastcontext.h"

#include <algorithm>
#include <cmath>

void QgsRayCastContext::setSingleResult( bool enable )
{
  mSingleResult = enable;
}

bool QgsRayCastContext::singleResult() const
{
  return mSingleResult;
}

float QgsRayCastContext::maximumDistance() const
{
  return mMaxDistance;
}

void QgsRayCastContext::setMaximumDistance( float distance )
{
  // A non-finite distance cannot bound the ray, fall back to the documented
  // default instead of silently rejecting every intersection downstream
  mMaxDistance = std::isfinite( distance ) ? distance : -1.0f;
}

void QgsRayCastContext::setAngleThreshold( float angle )
{
  // std::clamp passes NaN through untouched, which would silently disable
  // the cone filter for point cloud intersections; infinities clamp fine
  mAngleThreshold = std::isnan( angle ) ? 0.f : std::clamp( angle, 0.f, 90.f );
}

float QgsRayCastContext::angleThreshold() const
{
  return mAngleThreshold;
}
