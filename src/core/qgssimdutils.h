#ifndef QGSSIMDUTILS_H
#define QGSSIMDUTILS_H

#include "qgis_core.h"
#include <cstdint>
#include <algorithm>
#include <cmath>

/**
 * \brief SIMD utility functions for vectorized operations.
 *
 * This header provides SIMD-accelerated functions for common mathematical
 * operations used in QGIS processing. It uses compiler intrinsics for
 * AVX, SSE, and ARM NEON instruction sets.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsSimdUtils
{
  public:
    /**
     * Returns TRUE if AVX instructions are available on this platform.
     */
    static bool avxSupported();

    /**
     * Returns TRUE if AVX2 instructions are available on this platform.
     */
    static bool avx2Supported();

    /**
     * Returns TRUE if SSE4.1 instructions are available on this platform.
     */
    static bool sse41Supported();

    /**
     * Returns TRUE if ARM NEON instructions are available on this platform.
     */
    static bool neonSupported();

    /**
     * Vectorized addition of float arrays with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void addFloatAvx( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized multiplication of float arrays with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void multiplyFloatAvx( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized addition of float arrays with SSE.
     * \param result Result array (must be aligned to 16 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void addFloatSse( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized multiplication of float arrays with SSE.
     * \param result Result array (must be aligned to 16 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void multiplyFloatSse( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized square root calculation with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param input Input array
     * \param count Number of elements to process
     */
    static void sqrtFloatAvx( float *result, const float *input, std::size_t count );

    /**
     * Vectorized square root calculation with SSE.
     * \param result Result array (must be aligned to 16 bytes)
     * \param input Input array
     * \param count Number of elements to process
     */
    static void sqrtFloatSse( float *result, const float *input, std::size_t count );

    /**
     * Vectorized minimum calculation with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void minFloatAvx( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized maximum calculation with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param a First operand array
     * \param b Second operand array
     * \param count Number of elements to process
     */
    static void maxFloatAvx( float *result, const float *a, const float *b, std::size_t count );

    /**
     * Vectorized absolute value calculation with AVX.
     * \param result Result array (must be aligned to 32 bytes)
     * \param input Input array
     * \param count Number of elements to process
     */
    static void absFloatAvx( float *result, const float *input, std::size_t count );

    /**
     * Performs raster addition with SIMD acceleration.
     * Automatically selects the best available SIMD instruction set.
     * \param result Result raster array
     * \param raster1 First operand raster
     * \param raster2 Second operand raster
     * \param width Raster width
     * \param height Raster height
     * \param nodata NoData value to preserve
     */
    static void rasterAdd( float *result, const float *raster1, const float *raster2,
                          int width, int height, float nodata );

    /**
     * Performs raster multiplication with SIMD acceleration.
     * Automatically selects the best available SIMD instruction set.
     * \param result Result raster array
     * \param raster1 First operand raster
     * \param raster2 Second operand raster
     * \param width Raster width
     * \param height Raster height
     * \param nodata NoData value to preserve
     */
    static void rasterMultiply( float *result, const float *raster1, const float *raster2,
                               int width, int height, float nodata );

    /**
     * Allocates memory aligned to the specified boundary.
     * \param size Size in bytes
     * \param alignment Alignment boundary (must be power of 2)
     * \return Aligned memory pointer (must be freed with alignedFree)
     */
    static void *alignedAlloc( std::size_t size, std::size_t alignment );

    /**
     * Frees memory allocated with alignedAlloc.
     * \param ptr Memory pointer to free
     */
    static void alignedFree( void *ptr );

  private:
    // CPU feature detection
    static bool hasAvxSupport();
    static bool hasAvx2Support();
    static bool hasSse41Support();
    static bool hasNeonSupport();

    static bool sAvxSupported;
    static bool sAvx2Supported;
    static bool sSse41Supported;
    static bool sNeonSupported;
};

#endif // QGSSIMDUTILS_H
