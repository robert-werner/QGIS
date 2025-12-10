/***************************************************************************
  qgsopenclcoordinateprocessor.h
  --------------------------------------
  Date                 : December 2025
  Copyright            : (C) 2025 by QGIS Contributors
  Email                : qgis-developer@lists.osgeo.org
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/
#ifndef QGSOPENCLCOORDINATEPROCESSOR_H
#define QGSOPENCLCOORDINATEPROCESSOR_H

#include <QtGlobal>
#include <QVector>
#include <QVector3D>
#include <QVector4D>
#include <QMatrix4x4>
#include <QFile>

#include "qgis_core.h"
#include "qgsopenclutils.h"
#include "qgspointxy.h"

/**
 * \ingroup core
 * \class QgsOpenCLCoordinateProcessor
 * \brief OpenCL-based processor for converting geometry coordinates from WKB to screen space.
 *
 * This class provides GPU-accelerated coordinate transformation using OpenCL kernels,
 * including support for OpenCL-OpenGL interop to share vertex buffers.
 *
 * Usage:
 * \code{.cpp}
 * QVector<QgsPointXY> wkbPoints = getPointsFromWkb(geometry);
 * QgsOpenCLCoordinateProcessor processor;
 *
 * if (processor.isAvailable()) {
 *   QVector<QVector3D> screenVertices;
 *   processor.processCoordinates(wkbPoints, transformMatrix, screenVertices);
 *   // Use screenVertices for OpenGL rendering
 * }
 * \endcode
 *
 * \since QGIS 3.xx (experimental)
 */
class CORE_EXPORT QgsOpenCLCoordinateProcessor
{
  public:

    /**
     * Constructor for the OpenCL coordinate processor.
     */
    QgsOpenCLCoordinateProcessor();

    /**
     * Destructor.
     */
    ~QgsOpenCLCoordinateProcessor();

    /**
     * Returns TRUE if OpenCL is available and initialized for coordinate processing.
     */
    bool isAvailable() const { return mAvailable; }

    /**
     * Processes a batch of WKB coordinates to screen space using OpenCL.
     *
     * \param inputPoints Input points in world coordinates (from WKB)
     * \param transformMatrix 4x4 transformation matrix (model-view-projection)
     * \param[out] outputVertices Output vertices in screen space (for OpenGL)
     * \param zCoordinate Optional Z coordinate for 3D processing
     * \return TRUE if processing succeeded
     */
    bool processCoordinates(const QVector<QgsPointXY> &inputPoints,
                           const QMatrix4x4 &transformMatrix,
                           QVector<QVector3D> &outputVertices,
                           double zCoordinate = 0.0);

    /**
     * Processes coordinates using OpenCL-OpenGL interop to shared vertex buffer.
     *
     * \param inputPoints Input points in world coordinates
     * \param transformMatrix 4x4 transformation matrix
     * \param vboHandle OpenGL VBO handle for direct writing
     * \param vertexCount Number of vertices to process
     * \return TRUE if processing succeeded
     */
    bool processCoordinatesToVBO(const QVector<QgsPointXY> &inputPoints,
                                const QMatrix4x4 &transformMatrix,
                                unsigned int vboHandle,
                                size_t vertexCount,
                                double zCoordinate = 0.0);

    /**
     * Initializes or reinitializes the OpenCL context and program.
     * Called automatically by processCoordinates if needed.
     */
    bool initialize();

  private:

    bool mAvailable = false;
    bool mInitialized = false;

    // OpenCL objects
    cl::Context mContext;
    cl::CommandQueue mQueue;
    cl::Program mProgram;
    cl::Kernel mKernel;

    // OpenGL interop objects
    cl::Device mDevice;
    cl_mem mGlBuffer = nullptr;  // Shared buffer handle

    QString mErrorString;

    /**
     * Builds the OpenCL program from embedded source code.
     */
    bool buildProgram();

    /**
     * Creates the coordinate transformation kernel.
     */
    bool createKernel();

    /**
     * Gets the embedded OpenCL source code for coordinate processing.
     */
    static QString getProgramSource();
};

#endif // QGSOPENCLCOORDINATEPROCESSOR_H
