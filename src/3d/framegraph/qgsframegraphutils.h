/***************************************************************************
  qgsframegraphutils.h
  --------------------------------------
  Date                 : August 2024
  Copyright            : (C) 2024 by Mike Krus / Benoit De Mezzo
  Email                : mike dot krus at kdab dot com / benoit dot de dot mezzo at oslandia dot com
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#ifndef QGSFRAMEGRAPH_UTILS_H
#define QGSFRAMEGRAPH_UTILS_H

#include <QString>
#include <QStringList>

#define SIP_NO_FILE

// The framegraph dump helpers only handle Qt3D nodes through pointers:
// forward declarations keep this header cheap to parse — the concrete
// headers live in qgsframegraphutils.cpp
namespace Qt3DCore
{
  class QEntity;
  class QNode;
} //namespace Qt3DCore

namespace Qt3DRender
{
  class QAbstractTexture;
  class QFrameGraphNode;
} //namespace Qt3DRender


/**
 * \ingroup qgis_3d
 * \brief Util class to dump Qt3D framegraph or scenegraph.
 * \since QGIS 3.40
 */
class QgsFrameGraphUtils
{
  public:
    struct FgDumpContext
    {
        quint64 lowestId = 0;
    };

    //! Returns a tree view of the scene graph starting from \a node. The object ids will be given relatively to the \a context lowestId.
    static QStringList dumpSceneGraph( const Qt3DCore::QNode *node, FgDumpContext context );

    //! Returns a tree view of the frame graph starting from \a node. The object ids will be given relatively to the \a context lowestId.
    static QStringList dumpFrameGraph( const Qt3DCore::QNode *node, FgDumpContext context );

  private:
    static QString formatIdName( FgDumpContext context, quint64 id, const QString &name );

    static QString formatIdName( FgDumpContext context, const Qt3DRender::QAbstractTexture *texture );

    static QString formatNode( FgDumpContext context, const Qt3DCore::QNode *n );

    static QString formatList( const QStringList &lst );

    static QString formatLongList( const QStringList &lst, int level );

    static QString formatField( const QString &name, const QString &value );

    static QString dumpSGEntity( FgDumpContext context, const Qt3DCore::QEntity *n, int level );

    static QStringList dumpSG( FgDumpContext context, const Qt3DCore::QNode *n, int level = 0 );

    static QString dumpFGNode( FgDumpContext context, const Qt3DRender::QFrameGraphNode *n );

    static QStringList dumpFG( FgDumpContext context, const Qt3DCore::QNode *n, int level = 0 );
};

#endif // QGSFRAMEGRAPH_UTILS_H
