/***************************************************************************
  testqgs3danimationsettings.cpp
  -------------------------------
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
#include <limits>

#include "qgs3danimationsettings.h"
#include "qgsapplication.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgs3DAnimationSettings : public QgsTest
{
    Q_OBJECT

  public:
    TestQgs3DAnimationSettings()
      : QgsTest( u"3D Animation Settings"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void emptySettings();
    void interpolationBasics();
    void yawTakesTheShortestPath();
    void duplicateTimestamps();
    void setKeyframesSortsAndSanitizes();
    void xmlRoundTripSortsKeyframes();
    void xmlSanitizesEasingAndKeyframes();
};

void TestQgs3DAnimationSettings::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgs3DAnimationSettings::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgs3DAnimationSettings::emptySettings()
{
  Qgs3DAnimationSettings settings;
  QCOMPARE( settings.duration(), 0.0f );
  QVERIFY( settings.keyFrames().isEmpty() );

  const Qgs3DAnimationSettings::Keyframe frame = settings.interpolate( 5.0f );
  QCOMPARE( frame.time, 0.0f );
  QCOMPARE( frame.dist, 0.0f );
}

void TestQgs3DAnimationSettings::interpolationBasics()
{
  Qgs3DAnimationSettings::Keyframes frames;
  Qgs3DAnimationSettings::Keyframe start;
  start.time = 0;
  start.point.set( 0, 0, 0 );
  start.dist = 100;
  start.pitch = 10;
  start.yaw = 20;
  frames << start;

  Qgs3DAnimationSettings::Keyframe end;
  end.time = 1;
  end.point.set( 10, 0, 0 );
  end.dist = 200;
  end.pitch = 30;
  end.yaw = 40;
  frames << end;

  Qgs3DAnimationSettings settings;
  settings.setKeyframes( frames );
  QCOMPARE( settings.duration(), 1.0f );

  // outside the keyframe range clamps to the boundary frames
  QCOMPARE( settings.interpolate( -1.0f ).point.x(), 0.0 );
  QCOMPARE( settings.interpolate( 42.0f ).point.x(), 10.0 );

  // midpoint with the default linear easing
  const Qgs3DAnimationSettings::Keyframe mid = settings.interpolate( 0.5f );
  QVERIFY( qgsDoubleNear( mid.point.x(), 5.0, 1e-5 ) );
  QVERIFY( qgsDoubleNear( mid.dist, 150.0, 1e-5 ) );
  QVERIFY( qgsDoubleNear( mid.pitch, 20.0, 1e-5 ) );
  QVERIFY( qgsDoubleNear( mid.yaw, 30.0, 1e-5 ) );
}

void TestQgs3DAnimationSettings::yawTakesTheShortestPath()
{
  Qgs3DAnimationSettings::Keyframes frames;
  Qgs3DAnimationSettings::Keyframe start;
  start.time = 0;
  start.yaw = 350;
  frames << start;

  Qgs3DAnimationSettings::Keyframe end;
  end.time = 1;
  end.yaw = 10;
  frames << end;

  Qgs3DAnimationSettings settings;
  settings.setKeyframes( frames );

  // crossing 0 degrees must interpolate across the seam, not the long way round
  const Qgs3DAnimationSettings::Keyframe mid = settings.interpolate( 0.5f );
  QVERIFY( qgsDoubleNear( mid.yaw, 360.0, 1e-4 ) );
}

void TestQgs3DAnimationSettings::duplicateTimestamps()
{
  Qgs3DAnimationSettings::Keyframes frames;
  Qgs3DAnimationSettings::Keyframe a;
  a.time = 1;
  a.point.set( 5, 0, 0 );
  frames << a;
  frames << a; // same timestamp must not divide by zero

  Qgs3DAnimationSettings::Keyframe b;
  b.time = 2;
  b.point.set( 7, 0, 0 );
  frames << b;

  Qgs3DAnimationSettings settings;
  settings.setKeyframes( frames );

  const Qgs3DAnimationSettings::Keyframe atDuplicate = settings.interpolate( 1.0f );
  QVERIFY( std::isfinite( atDuplicate.point.x() ) );
  QCOMPARE( atDuplicate.time, 1.0f );

  const Qgs3DAnimationSettings::Keyframe afterDuplicates = settings.interpolate( 1.5f );
  QVERIFY( std::isfinite( afterDuplicates.point.x() ) );
}

void TestQgs3DAnimationSettings::setKeyframesSortsAndSanitizes()
{
  Qgs3DAnimationSettings::Keyframes frames;
  Qgs3DAnimationSettings::Keyframe late;
  late.time = 4;
  late.point.set( 40, 0, 0 );
  frames << late;

  Qgs3DAnimationSettings::Keyframe early;
  early.time = 1;
  early.point.set( 10, 0, 0 );
  frames << early;

  Qgs3DAnimationSettings::Keyframe broken;
  broken.time = std::numeric_limits<float>::quiet_NaN();
  broken.point.set( 99, 0, 0 );
  frames << broken;

  Qgs3DAnimationSettings settings;
  settings.setKeyframes( frames );

  const Qgs3DAnimationSettings::Keyframes sanitized = settings.keyFrames();
  QCOMPARE( sanitized.size(), 2 );
  QCOMPARE( sanitized.at( 0 ).time, 1.0f );
  QCOMPARE( sanitized.at( 1 ).time, 4.0f );
  QCOMPARE( settings.duration(), 4.0f );
}

void TestQgs3DAnimationSettings::xmlRoundTripSortsKeyframes()
{
  // deliberately unsorted keyframes, as a hand-edited project file could contain
  QDomDocument doc;
  QDomElement root = doc.createElement( u"animation3d"_s );
  root.setAttribute( u"interpolation"_s, 1 ); // QEasingCurve::InQuad
  QDomElement keyframes = doc.createElement( u"keyframes"_s );
  auto addKeyframe = [&doc, &keyframes]( int time, int x ) {
    QDomElement keyframe = doc.createElement( u"keyframe"_s );
    keyframe.setAttribute( u"time"_s, time );
    keyframe.setAttribute( u"x"_s, x );
    keyframe.setAttribute( u"y"_s, 0 );
    keyframe.setAttribute( u"z"_s, 0 );
    keyframe.setAttribute( u"dist"_s, 0 );
    keyframe.setAttribute( u"pitch"_s, 0 );
    keyframe.setAttribute( u"yaw"_s, 0 );
    keyframes.appendChild( keyframe );
  };
  addKeyframe( 2, 20 );
  addKeyframe( 0, 0 );
  addKeyframe( 1, 10 );
  root.appendChild( keyframes );

  Qgs3DAnimationSettings settings;
  settings.readXml( root );
  QCOMPARE( settings.keyFrames().size(), 3 );
  QCOMPARE( settings.keyFrames().at( 0 ).time, 0.0f );
  QCOMPARE( settings.keyFrames().at( 1 ).time, 1.0f );
  QCOMPARE( settings.keyFrames().at( 2 ).time, 2.0f );
  QCOMPARE( settings.duration(), 2.0f );
  QCOMPARE( settings.easingCurve().type(), QEasingCurve::InQuad );

  // a round trip through writeXml keeps the sorted order and the easing curve
  QDomDocument outDoc;
  const QDomElement written = settings.writeXml( outDoc );
  Qgs3DAnimationSettings reloaded;
  reloaded.readXml( written );
  QCOMPARE( reloaded.keyFrames().size(), 3 );
  QCOMPARE( reloaded.duration(), 2.0f );
  QCOMPARE( reloaded.easingCurve().type(), QEasingCurve::InQuad );
}

void TestQgs3DAnimationSettings::xmlSanitizesEasingAndKeyframes()
{
  QDomDocument doc;
  QDomElement root = doc.createElement( u"animation3d"_s );
  root.setAttribute( u"interpolation"_s, -99 ); // out of range: fall back to linear
  QDomElement keyframes = doc.createElement( u"keyframes"_s );

  QDomElement good = doc.createElement( u"keyframe"_s );
  good.setAttribute( u"time"_s, 0 );
  good.setAttribute( u"x"_s, 0 );
  good.setAttribute( u"y"_s, 0 );
  good.setAttribute( u"z"_s, 0 );
  good.setAttribute( u"dist"_s, 0 );
  good.setAttribute( u"pitch"_s, 0 );
  good.setAttribute( u"yaw"_s, 0 );
  keyframes.appendChild( good );

  QDomElement broken = doc.createElement( u"keyframe"_s );
  broken.setAttribute( u"time"_s, u"not-a-number"_s );
  broken.setAttribute( u"x"_s, 0 );
  broken.setAttribute( u"y"_s, 0 );
  broken.setAttribute( u"z"_s, 0 );
  broken.setAttribute( u"dist"_s, 0 );
  broken.setAttribute( u"pitch"_s, 0 );
  broken.setAttribute( u"yaw"_s, 0 );
  keyframes.appendChild( broken );

  root.appendChild( keyframes );

  Qgs3DAnimationSettings settings;
  settings.readXml( root );
  QCOMPARE( settings.easingCurve().type(), QEasingCurve::Linear );
  // "not-a-number" parses to 0 rather than failing, so the frame survives with time 0;
  // the key point is that reading never produces non-finite values
  const Qgs3DAnimationSettings::Keyframes loaded = settings.keyFrames();
  QCOMPARE( loaded.size(), 2 );
  for ( const Qgs3DAnimationSettings::Keyframe &kf : loaded )
    QVERIFY( std::isfinite( kf.time ) );
}

QGSTEST_MAIN( TestQgs3DAnimationSettings )
#include "testqgs3danimationsettings.moc"
