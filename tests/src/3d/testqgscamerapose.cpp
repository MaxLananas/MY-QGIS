/***************************************************************************
  testqgscamerapose.cpp
  ---------------------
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

#include "qgscamerapose.h"
#include "qgstest.h"

#include <QDomDocument>
#include <QDomElement>
#include <QString>

using namespace Qt::StringLiterals;

class TestQgsCameraPose : public QgsTest
{
    Q_OBJECT

  public:
    TestQgsCameraPose()
      : QgsTest( u"Camera Pose"_s, u"3d"_s )
    {}

  private slots:
    void initTestCase();
    void cleanupTestCase();

    void settersRejectNonFiniteValues();
    void settersClampToDocumentedRanges();
    void xmlRoundTrip();
    void readXmlSanitizesHostileValues();
};

void TestQgsCameraPose::initTestCase()
{
  QgsApplication::init();
  QgsApplication::initQgis();
}

void TestQgsCameraPose::cleanupTestCase()
{
  QgsApplication::exitQgis();
}

void TestQgsCameraPose::settersRejectNonFiniteValues()
{
  QgsCameraPose pose;
  pose.setCenterPoint( QgsVector3D( 1, 2, 3 ) );
  pose.setDistanceFromCenterPoint( 100.0f );
  pose.setPitchAngle( 45.0f );

  pose.setCenterPoint( QgsVector3D( std::numeric_limits<double>::quiet_NaN(), 0, 0 ) );
  pose.setDistanceFromCenterPoint( std::numeric_limits<float>::quiet_NaN() );
  pose.setPitchAngle( std::numeric_limits<float>::quiet_NaN() );

  QCOMPARE( pose.centerPoint(), QgsVector3D( 1, 2, 3 ) );
  QGSCOMPARENEAR( pose.distanceFromCenterPoint(), 100.0, 1e-6 );
  QGSCOMPARENEAR( pose.pitchAngle(), 45.0, 1e-6 );
}

void TestQgsCameraPose::settersClampToDocumentedRanges()
{
  QgsCameraPose pose;

  pose.setDistanceFromCenterPoint( 2.0f ); // below the minimum viewing distance
  QGSCOMPARENEAR( pose.distanceFromCenterPoint(), 10.0, 1e-6 );

  pose.setPitchAngle( 270.0f );
  QGSCOMPARENEAR( pose.pitchAngle(), 180.0, 1e-6 );
  pose.setPitchAngle( -10.0f );
  QGSCOMPARENEAR( pose.pitchAngle(), 0.0, 1e-6 );
}

void TestQgsCameraPose::xmlRoundTrip()
{
  QgsCameraPose original;
  original.setCenterPoint( QgsVector3D( 10, 20, 5 ) );
  original.setDistanceFromCenterPoint( 250.0f );
  original.setPitchAngle( 60.0f );
  original.setHeadingAngle( 135.0f );

  QDomDocument doc;
  const QDomElement written = original.writeXml( doc );

  QgsCameraPose loaded;
  loaded.readXml( written );

  QCOMPARE( loaded.centerPoint(), QgsVector3D( 10, 20, 5 ) );
  QGSCOMPARENEAR( loaded.distanceFromCenterPoint(), 250.0, 1e-6 );
  QGSCOMPARENEAR( loaded.pitchAngle(), 60.0, 1e-6 );
  QGSCOMPARENEAR( loaded.headingAngle(), 135.0, 1e-6 );
}

void TestQgsCameraPose::readXmlSanitizesHostileValues()
{
  QDomDocument doc;
  QDomElement elem = doc.createElement( u"camera-pose"_s );
  elem.setAttribute( u"x"_s, u"nan"_s );
  elem.setAttribute( u"y"_s, u"0"_s );
  elem.setAttribute( u"z"_s, u"0"_s );
  elem.setAttribute( u"dist"_s, u"nan"_s );
  elem.setAttribute( u"pitch"_s, u"nan"_s );
  elem.setAttribute( u"heading"_s, u"nan"_s );
  doc.appendChild( elem );

  QgsCameraPose pose;
  pose.setCenterPoint( QgsVector3D( 7, 8, 9 ) );
  pose.setDistanceFromCenterPoint( 500.0f );
  pose.setPitchAngle( 30.0f );
  pose.setHeadingAngle( 90.0f );

  pose.readXml( elem );

  // invalid attributes leave the previous valid state untouched
  // (heading falls back the same way instead of adopting a NaN)
  QCOMPARE( pose.centerPoint(), QgsVector3D( 7, 8, 9 ) );
  QGSCOMPARENEAR( pose.distanceFromCenterPoint(), 500.0, 1e-6 );
  QGSCOMPARENEAR( pose.pitchAngle(), 30.0, 1e-6 );
  QGSCOMPARENEAR( pose.headingAngle(), 90.0, 1e-6 );
}

QGSTEST_MAIN( TestQgsCameraPose )
#include "testqgscamerapose.moc"
