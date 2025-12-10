/***************************************************************************
  qgsopenclcoordinateprocessor.cpp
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

#include "qgsopenclcoordinateprocessor.h"

#include <QtGlobal>
#include <QOpenGLBuffer>
#include <QOpenGLContext>
#include <QMessageLogContext>
#include <QStandardPaths>

#include "qgis.h"
#include "qgspointxy.h"
#include "qgsmessageoutput.h"
#include "qgsmessagelog.h"
#include "qgsexception.h"
#include "qgsopenclutils.h"

// OpenCL C++ API
#ifdef OPENCL_USE_NEW_HEADER
#include <CL/opencl.hpp>
#else
#include <CL/cl2.hpp>
#endif

// OpenGL includes for interop
#include <QOpenGLExtraFunctions>

QgsOpenCLCoordinateProcessor::QgsOpenCLCoordinateProcessor()
{
  // Check if OpenCL is available
  if (!QgsOpenClUtils::enabled() || !QgsOpenClUtils::available()) {
    mAvailable = false;
    return;
  }

  mAvailable = true;

  // Initialize will be called lazily when needed
}

QgsOpenCLCoordinateProcessor::~QgsOpenCLCoordinateProcessor()
{
  // Clean up OpenCL objects
  if (mGlBuffer) {
    clReleaseMemObject(mGlBuffer);
    mGlBuffer = nullptr;
  }
}

bool QgsOpenCLCoordinateProcessor::initialize()
{
  if (mInitialized) {
    return true;
  }

  try {
    mContext = cl::Context(QgsOpenClUtils::context());
    mDevice = cl::Device(QgsOpenClUtils::activeDevice());
    mQueue = cl::CommandQueue(QgsOpenClUtils::commandQueue());

    if (!buildProgram()) {
      return false;
    }

    if (!createKernel()) {
      return false;
    }

    mInitialized = true;
    return true;

  } catch (const cl::Error &e) {
    mErrorString = QString("OpenCL error during initialization: %1 (%2)")
                   .arg(QString::fromStdString(e.what()))
                   .arg(e.err());
    QgsMessageLog::logMessage(mErrorString, QStringLiteral("OpenCL"));
    return false;
  }
}

bool QgsOpenCLCoordinateProcessor::processCoordinates(
    const QVector<QgsPointXY> &inputPoints,
    const QMatrix4x4 &transformMatrix,
    QVector<QVector3D> &outputVertices,
    double zCoordinate)
{
  if (!mAvailable || !initialize()) {
    return false;
  }

  if (inputPoints.isEmpty()) {
    return true;
  }

  try {
    size_t vertexCount = static_cast<size_t>(inputPoints.size());

    // Prepare input data
    QVector<cl_float2> inputData(vertexCount);
    for (int i = 0; i < inputPoints.size(); ++i) {
      inputData[i] = { static_cast<cl_float>(inputPoints[i].x()),
                      static_cast<cl_float>(inputPoints[i].y()) };
    }

    // Prepare transform matrix as float16
    cl_float16 matrixData;
    const float* matrixValues = transformMatrix.data();
    for (int i = 0; i < 16; ++i) {
      matrixData.s[i] = matrixValues[i];
    }

    // Create buffers
    cl::Buffer inputBuffer(mContext, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                          vertexCount * sizeof(cl_float2), inputData.data());

    cl::Buffer matrixBuffer(mContext, CL_MEM_READ_ONLY | CL_MEM_COPY_HOST_PTR,
                           sizeof(cl_float16), &matrixData);

    cl::Buffer outputBuffer(mContext, CL_MEM_WRITE_ONLY,
                           vertexCount * sizeof(cl_float3));

    // Set kernel arguments
    mKernel.setArg(0, inputBuffer);
    mKernel.setArg(1, matrixBuffer);
    mKernel.setArg(2, outputBuffer);
    mKernel.setArg(3, static_cast<cl_float>(zCoordinate));
    mKernel.setArg(4, static_cast<cl_uint>(vertexCount));

    // Execute kernel
    cl::NDRange globalSize(vertexCount);
    mQueue.enqueueNDRangeKernel(mKernel, cl::NullRange, globalSize);

    // Read results
    outputVertices.resize(vertexCount);
    mQueue.enqueueReadBuffer(outputBuffer, CL_TRUE, 0,
                            vertexCount * sizeof(cl_float3),
                            outputVertices.data());

    mQueue.finish();
    return true;

  } catch (const cl::Error &e) {
    mErrorString = QString("OpenCL error during coordinate processing: %1 (%2)")
                   .arg(QString::fromStdString(e.what()))
                   .arg(e.err());
    QgsMessageLog::logMessage(mErrorString, QStringLiteral("OpenCL"));
    return false;
  }
}

bool QgsOpenCLCoordinateProcessor::processCoordinatesToVBO(
    const QVector<QgsPointXY> &inputPoints,
    const QMatrix4x4 &transformMatrix,
    unsigned int vboHandle,
    size_t vertexCount,
    double zCoordinate)
{
  // This method would use OpenCL-OpenGL interop to write directly to VBO
  // Implementation would require OpenGL context sharing
  // For now, fall back to regular processing

  QVector<QVector3D> tempOutput;
  bool success = processCoordinates(inputPoints, transformMatrix, tempOutput, zCoordinate);

  if (success && !tempOutput.isEmpty()) {
    // Copy to OpenGL VBO
    // Note: This requires active OpenGL context
    // Implementation would bind and update the VBO with tempOutput.data()
  }

  return success;
}

bool QgsOpenCLCoordinateProcessor::buildProgram()
{
  try {
    QString sourceCode = getProgramSource();
    if (sourceCode.isEmpty()) {
      return false;
    }

    mProgram = cl::Program(QgsOpenClUtils::buildProgram(sourceCode));
    return true;

  } catch (const cl::Error &e) {
    mErrorString = QString("Failed to build OpenCL program: %1 (%2)")
                   .arg(QString::fromStdString(e.what()))
                   .arg(e.err());
    QgsMessageLog::logMessage(mErrorString, QStringLiteral("OpenCL"));
    return false;
  }
}

bool QgsOpenCLCoordinateProcessor::createKernel()
{
  try {
    mKernel = cl::Kernel(mProgram, "transformCoordinates");
    return true;

  } catch (const cl::Error &e) {
    mErrorString = QString("Failed to create kernel: %1 (%2)")
                   .arg(QString::fromStdString(e.what()))
                   .arg(e.err());
    QgsMessageLog::logMessage(mErrorString, QStringLiteral("OpenCL"));
    return false;
  }
}

QString QgsOpenCLCoordinateProcessor::getProgramSource()
{
  // Try to load from standard location first
  QString sourceFile = QgsOpenClUtils::sourceFromBaseName(QStringLiteral("coordinate_transform"));
  QString sourceCode = QString();

  if (QFile::exists(sourceFile)) {
    sourceCode = QgsOpenClUtils::sourceFromPath(sourceFile);
    if (!sourceCode.isEmpty()) {
      return sourceCode;
    }
  }

  // Fallback to embedded source code
  return QStringLiteral(R"CL_PROGRAM(
/*
 * OpenCL kernel for transforming WKB coordinates to screen space
 * Embedded fallback version
 */

float4 matrixMultiply(const float16 matrix, const float4 vector) {
    float4 result;
    result.x = matrix.s0*vector.x + matrix.s1*vector.y + matrix.s2*vector.z + matrix.s3*vector.w;
    result.y = matrix.s4*vector.x + matrix.s5*vector.y + matrix.s6*vector.z + matrix.s7*vector.w;
    result.z = matrix.s8*vector.x + matrix.s9*vector.y + matrix.sa*vector.z + matrix.sb*vector.w;
    result.w = matrix.sc*vector.x + matrix.sd*vector.y + matrix.se*vector.z + matrix.sf*vector.w;
    return result;
}

__kernel void transformCoordinates(__global float2 *inputPoints,
                                  __global float16 *transformMatrix,
                                  __global float3 *outputVertices,
                                  float zCoordinate,
                                  unsigned int vertexCount)
{
    unsigned int gid = get_global_id(0);

    if (gid >= vertexCount) {
        return;
    }

    // Get input point
    float2 inputPoint = inputPoints[gid];

    // Create 4D vector for transformation (x, y, z, 1.0)
    float4 worldPos = (float4)(inputPoint.x, inputPoint.y, zCoordinate, 1.0f);

    // Apply transformation matrix
    float4 screenPos = matrixMultiply(*transformMatrix, worldPos);

    // Perspective divide and convert to screen coordinates
    if (screenPos.w != 0.0f) {
        screenPos.x /= screenPos.w;
        screenPos.y /= screenPos.w;
        screenPos.z /= screenPos.w;
    }

    // Store output vertex (x, y, z)
    outputVertices[gid] = (float3)(screenPos.x, screenPos.y, screenPos.z);
}
)CL_PROGRAM");
}

// Export the following symbols for use by my_plugin
#if 0
// These need to be included in a public header file for linking purposes
// The constructor, destructor, and methods need to be declared as Q_DECL_EXPORT
#endif
