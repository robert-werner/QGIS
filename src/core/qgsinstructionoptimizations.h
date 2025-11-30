/* - qgsinstructionoptimizations.h ------------------------------------ *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 **************************************************************************/

#ifndef QGSINSTRUCTIONOPTIMIZATIONS_H
#define QGSINSTRUCTIONOPTIMIZATIONS_H

#include "qgis_core.h"
#include <qglobal.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * \brief Instruction-level optimizations for GIS processing.
 *
 * This header provides low-level CPU instruction optimizations for
 * common GIS computational patterns, including prefetching, branch
 * prediction hints, and specialized math operations.
 *
 * \ingroup core
 * \since QGIS 3.40
 */

// Forward declarations for types
typedef struct {
    double x, y, z;
} Vector3D;

typedef struct {
    double data[4]; // SSE/AVX alignment
} AlignedDouble4;

/**
 * Hardware prefetching utilities.
 * Prefetches data into CPU cache to reduce memory access latency.
 */
void CORE_EXPORT qgs_prefetch_read(const void *addr);
void CORE_EXPORT qgs_prefetch_write(const void *addr);
void CORE_EXPORT qgs_prefetch_nta(const void *addr);

/**
 * Branch prediction hints for conditional operations.
 */
#define QGS_LIKELY(x)   __builtin_expect(!!(x), 1)
#define QGS_UNLIKELY(x) __builtin_expect(!!(x), 0)

/**
 * Memory barrier and synchronization primitives.
 */
void CORE_EXPORT qgs_memory_barrier();
void CORE_EXPORT qgs_read_barrier();
void CORE_EXPORT qgs_write_barrier();

/**
 * Fast math operations using CPU instructions.
 */

/**
 * Computes fast reciprocal square root.
 * Useful for vector normalization and terrain analysis.
 * \param x Input value
 * \return 1/sqrt(x) approximation
 */
float CORE_EXPORT qgs_fast_rsqrt(float x);

/**
 * Computes fast reciprocal.
 * \param x Input value
 * \return 1/x approximation
 */
float CORE_EXPORT qgs_fast_rcp(float x);

/**
 * Single-precision sine approximation using Taylor series.
 * Faster than std::sin() for bulk operations.
 * \param x Angle in radians
 * \return Sine approximation
 */
float CORE_EXPORT qgs_fast_sin(float x);

/**
 * Single-precision cosine approximation.
 * \param x Angle in radians
 * \return Cosine approximation
 */
float CORE_EXPORT qgs_fast_cos(float x);

/**
 * Fast distance squared calculation (avoids sqrt).
 * \param x1,y1 First point coordinates
 * \param x2,y2 Second point coordinates
 * \return Squared distance
 */
double CORE_EXPORT qgs_distance_squared(double x1, double y1, double x2, double y2);

/**
 * Fast dot product calculation.
 * \param a First vector
 * \param b Second vector
 * \return Dot product result
 */
double CORE_EXPORT qgs_dot_product(const Vector3D *a, const Vector3D *b);

/**
 * Fast vector normalization.
 * \param v Input vector
 * \param result Output normalized vector
 */
void CORE_EXPORT qgs_normalize_vector(const Vector3D *v, Vector3D *result);

/**
 * Cache-efficient matrix operations.
 */

/**
 * Performs optimized 4x4 matrix multiplication.
 * \param result Output matrix (C = A * B)
 * \param a First matrix
 * \param b Second matrix
 */
void CORE_EXPORT qgs_matrix4x4_multiply(double result[16],
                                       const double a[16],
                                       const double b[16]);

/**
 * Optimized coordinate transformation using affine matrices.
 * Commonly used for map projections and coordinate reference system transformations.
 * \param x,y Input coordinates (transformed in-place)
 * \param transform_matrix 6-element affine transformation matrix [a, b, c, d, e, f]
 */
void CORE_EXPORT qgs_affine_transform(double *x, double *y,
                                    const double transform_matrix[6]);

/**
 * Batched coordinate transformations for multiple points.
 * \param x_coords X coordinate array
 * \param y_coords Y coordinate array
 * \param count Number of coordinates
 * \param matrix Affine transformation matrix
 */
void CORE_EXPORT qgs_batch_affine_transform(double *x_coords, double *y_coords,
                                          std::size_t count, const double matrix[6]);

/**
 * Spatial operations optimized for instruction pipelines.
 */

/**
 * Fast bounding box intersection test.
 * \param minX1,minY1,maxX1,maxY1 First bounding box
 * \param minX2,minY2,maxX2,maxY2 Second bounding box
 * \return TRUE if boxes intersect
 */
bool CORE_EXPORT qgs_bbox_intersects(double minX1, double minY1, double maxX1, double maxY1,
                                   double minX2, double minY2, double maxX2, double maxY2);

/**
 * Fast point-in-polygon test using ray casting algorithm.
 * Optimized for instruction-level parallelism.
 * \param testX,testY Test point coordinates
 * \param polyX,polyY Polygon vertex arrays
 * \param vertexCount Number of polygon vertices
 * \return TRUE if point is inside polygon
 */
bool CORE_EXPORT qgs_point_in_polygon(double testX, double testY,
                                    const double *polyX, const double *polyY,
                                    int vertexCount);

/**
 * Optimized line intersection calculation.
 * \param x1,y1,x2,y2 First line segment
 * \param x3,y3,x4,y4 Second line segment
 * \param intersectX,intersectY Output intersection point (if any)
 * \return TRUE if lines intersect
 */
bool CORE_EXPORT qgs_lines_intersect(double x1, double y1, double x2, double y2,
                                   double x3, double y3, double x4, double y4,
                                   double *intersectX, double *intersectY);

/**
 * Raster processing optimizations.
 */

/**
 * Fast bilinear interpolation for resampling.
 * \param src Source raster data
 * \param srcWidth,srcHeight Source dimensions
 * \param x,y Interpolation coordinates (0.0 to width/height)
 * \return Interpolated value
 */
float CORE_EXPORT qgs_bilinear_interpolate(const float *src, int srcWidth, int srcHeight,
                                         float x, float y);

/**
 * Optimized hillshade calculation using fast math.
 * \param elevation Elevation value
 * \param dx,dy Slope derivatives
 * \param azimuth Light azimuth (radians)
 * \param elevation_angle Light elevation (radians)
 * \return Hillshade value (0-255)
 */
unsigned char CORE_EXPORT qgs_calculate_hillshade(float elevation,
                                               float dx, float dy,
                                               float azimuth, float elevation_angle);

/**
 * Terrain analysis helpers using instruction optimizations.
 */

/**
 * Fast slope calculation from elevation derivatives.
 * \param dz_dx East-west slope
 * \param dz_dy North-south slope
 * \return Slope angle in degrees
 */
float CORE_EXPORT qgs_calculate_slope(float dz_dx, float dz_dy);

/**
 * Fast aspect calculation from slope derivatives.
 * \param dz_dx East-west slope
 * \param dz_dy North-south slope
 * \return Aspect angle in degrees (0 = north, 90 = east, etc.)
 */
float CORE_EXPORT qgs_calculate_aspect(float dz_dx, float dz_dy);

/**
 * Memory access patterns for cache efficiency.
 */

/**
 * Cache-friendly loop processing hint.
 * Use this to indicate that data access will be sequential.
 */
#define QGS_SEQUENTIAL_ACCESS __attribute__((optimize("O3"))) __attribute__((hot))

/**
 * Cache-friendly loop with prefetching.
 * \param array Data array to process
 * \param size Array size
 * \param stride Access stride (1 for sequential, >1 for strided)
 */
#define QGS_CACHE_FRIENDLY_LOOP(array, size, stride) \
    for (std::size_t i = 0; i < size; i += stride) { \
        qgs_prefetch_read(&array[i + 64]); \
        /* loop body */ \
    }

typedef void (*QgsProcessingCallback)(void *userData, std::size_t processedCount);

/**
 * Progress-aware processing loop with optimized progress updates.
 * \param total Total items to process
 * \param callback Progress callback function
 * \param userData User data for callback
 */
void CORE_EXPORT qgs_process_with_progress(std::size_t total,
                                         QgsProcessingCallback callback,
                                         void *userData);

/**
 * CPU instruction set detection and feature flags.
 */
typedef enum {
    QGS_CPU_FEATURES_NONE      = 0,
    QGS_CPU_FEATURES_SSE       = 1 << 0,
    QGS_CPU_FEATURES_SSE2      = 1 << 1,
    QGS_CPU_FEATURES_SSE3      = 1 << 2,
    QGS_CPU_FEATURES_SSSE3     = 1 << 3,
    QGS_CPU_FEATURES_SSE4_1    = 1 << 4,
    QGS_CPU_FEATURES_SSE4_2    = 1 << 5,
    QGS_CPU_FEATURES_AVX       = 1 << 6,
    QGS_CPU_FEATURES_AVX2      = 1 << 7,
    QGS_CPU_FEATURES_AVX512F   = 1 << 8,
    QGS_CPU_FEATURES_FMA       = 1 << 9,
    QGS_CPU_FEATURES_AES       = 1 << 10,
    QGS_CPU_FEATURES_POPCNT    = 1 << 11
} QgisCpuFeatures;

/**
 * Returns CPU features supported by the current processor.
 */
unsigned int CORE_EXPORT qgs_get_cpu_features();

/**
 * Check if specific CPU feature is available.
 * \param features CPU feature bitmask (from qgs_get_cpu_features())
 * \param feature Feature to check
 * \return TRUE if feature is supported
 */
bool CORE_EXPORT qgs_cpu_has_feature(unsigned int features, QgisCpuFeatures feature);

/**
 * Optimized memory copy operations.
 */

/**
 * Cache-aligned memory copy.
 * \param dest Destination buffer
 * \param src Source buffer
 * \param size Size in bytes
 */
void CORE_EXPORT qgs_aligned_copy(void *dest, const void *src, std::size_t size);

/**
 * Non-temporal memory copy (bypasses cache for large transfers).
 * \param dest Destination buffer
 * \param src Source buffer
 * \param size Size in bytes
 */
void CORE_EXPORT qgs_streaming_copy(void *dest, const void *src, std::size_t size);

/**
 * Atomic operations for thread-safe counters.
 */
typedef volatile long long qgs_atomic_counter;

/**
 * Atomic increment operation.
 * \param counter Counter to increment
 * \return New value after increment
 */
long long CORE_EXPORT qgs_atomic_increment(qgs_atomic_counter *counter);

/**
 * Atomic decrement operation.
 * \param counter Counter to decrement
 * \return New value after decrement
 */
long long CORE_EXPORT qgs_atomic_decrement(qgs_atomic_counter *counter);

#ifdef __cplusplus
} // extern "C"
#endif

#endif // QGSINSTRUCTIONOPTIMIZATIONS_H
