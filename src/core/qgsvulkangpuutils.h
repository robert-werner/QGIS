/* - qgsvulkangpuutils.h ------------------------------------------------- *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 **************************************************************************/

#ifndef QGSVULKANGPUUTILS_H
#define QGSVULKANGPUUTILS_H

#include "qgis_core.h"
#include <qglobal.h>
#include <qvector.h>
#include <qmap.h>
#include <qstring.h>
#include <memory>

#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
#include <QVulkanInstance>
#endif

/**
 * \brief Vulkan GPU acceleration utilities for QGIS processing.
 *
 * This header provides Vulkan compute shader acceleration for common
 * GIS operations. Vulkan offers better cross-platform support and
 * more predictable performance than OpenCL for modern GPU architectures.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsVulkanGpuUtils
{
  public:
    /**
     * Enumeration of supported Vulkan compute operations.
     */
    enum ComputeOperation
    {
      RasterArithmetic,     //!< Basic raster arithmetic operations (add, multiply, etc.)
      RasterAlgebra,        //!< Complex raster algebra expressions
      TerrainAnalysis,      //!< Hillshade, slope, aspect calculations
      BufferOperations,     //!< Memory buffer operations and transfers
      Convolution,          //!< Convolution operations (blur, sharpen, edge detection)
      Interpolation,        //!< Interpolation operations
    };

    /**
     * Returns TRUE if Vulkan is available and supported on this platform.
     */
    static bool vulkanSupported();

    /**
     * Returns TRUE if Vulkan compute shaders are supported.
     */
    static bool computeShadersSupported();

    /**
     * Returns the Vulkan device information string for the active device.
     */
    static QString deviceInfo();

    /**
     * Initializes Vulkan for compute operations.
     * Should be called before any compute operations.
     * \return TRUE if initialization was successful
     */
    static bool initialize();

    /**
     * Performs raster addition using Vulkan compute shaders.
     * \param result Output buffer (device or host memory)
     * \param raster1 First input raster
     * \param raster2 Second input raster
     * \param width Raster width
     * \param height Raster height
     * \param nodata NoData value handling
     * \return TRUE if operation completed successfully
     */
    static bool rasterAdd( float *result, const float *raster1, const float *raster2,
                          int width, int height, float nodata = -9999.0f );

    /**
     * Performs raster multiplication using Vulkan compute shaders.
     * \param result Output buffer
     * \param raster1 First input raster
     * \param raster2 Second input raster
     * \param width Raster width
     * \param height Raster height
     * \param nodata NoData value handling
     * \return TRUE if operation completed successfully
     */
    static bool rasterMultiply( float *result, const float *raster1, const float *raster2,
                               int width, int height, float nodata = -9999.0f );

    /**
     * Computes hillshade using Vulkan compute shaders.
     * \param result Output hillshade raster
     * \param elevation Input elevation raster
     * \param width Raster width
     * \param height Raster height
     * \param azimuth Light azimuth angle in degrees
     * \param elevation Light elevation angle in degrees
     * \param zScale Vertical exaggeration
     * \return TRUE if operation completed successfully
     */
    static bool computeHillshade( float *result, const float *elevation,
                                 int width, int height,
                                 float azimuth = 315.0f, float elevationAngle = 45.0f,
                                 float zScale = 1.0f );

    /**
     * Computes slope using Vulkan compute shaders.
     * \param result Output slope raster in degrees
     * \param elevation Input elevation raster
     * \param width Raster width
     * \param height Raster height
     * \param zScale Vertical exaggeration
     * \return TRUE if operation completed successfully
     */
    static bool computeSlope( float *result, const float *elevation,
                             int width, int height, float zScale = 1.0f );

    /**
     * Computes aspect using Vulkan compute shaders.
     * \param result Output aspect raster in degrees
     * \param elevation Input elevation raster
     * \param width Raster width
     * \param height Raster height
     * \return TRUE if operation completed successfully
     */
    static bool computeAspect( float *result, const float *elevation,
                              int width, int height );

    /**
     * Performs general raster algebra using Vulkan compute shaders.
     * \param result Output raster
     * \param expression Raster algebra expression
     * \param rasters Map of raster variables used in expression
     * \param width Raster width
     * \param height Raster height
     * \return TRUE if operation completed successfully
     */
    static bool rasterAlgebra( float *result, const QString &expression,
                              const QMap<QString, const float *> &rasters,
                              int width, int height );

    /**
     * Computes convolution operation using Vulkan compute shaders.
     * \param result Output raster
     * \param input Input raster
     * \param kernel Convolution kernel matrix
     * \param kernelSize Size of kernel (e.g., 3 for 3x3 kernel)
     * \param width Raster width
     * \param height Raster height
     * \param nodata NoData value
     * \return TRUE if operation completed successfully
     */
    static bool convolve( float *result, const float *input, const float *kernel,
                         int kernelSize, int width, int height, float nodata = -9999.0f );

    /**
     * Creates a Vulkan shader for the specified compute operation.
     * \param operation Type of compute operation
     * \return Vulkan shader code as SPIR-V binary, or empty if not supported
     */
    static QByteArray createComputeShader( ComputeOperation operation );

    /**
     * Cleans up Vulkan resources.
     * Should be called when done with Vulkan operations.
     */
    static void cleanup();

  private:
    // Vulkan instance and device management
    static bool initializeVulkan();
    static bool createComputePipeline( ComputeOperation operation );
    static bool setupBuffers( int width, int height );

    // Shader compilation and management
    static bool compileShaderToSPIRV( const QByteArray &glslSource, QByteArray &spirvOutput );
    static QByteArray loadShaderFromResource( const QString &resourcePath );

    // Memory management
    static bool createDeviceBuffers( std::size_t size );
    static bool copyToDevice( const float *hostData, std::size_t size );
    static bool copyFromDevice( float *hostData, std::size_t size );

    // Internal state
    static bool sInitialized;
    static bool sSupported;
    static QString sDeviceInfo;
#if QT_VERSION >= QT_VERSION_CHECK(6, 0, 0)
    static std::unique_ptr<QVulkanInstance> sInstance;
#endif

    // Shader cache
    static QMap<ComputeOperation, QByteArray> sShaderCache;
};

#endif // QGSVULKANGPUUTILS_H
