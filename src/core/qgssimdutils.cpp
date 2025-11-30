/* - qgssimdutils.cpp ------------------------------------------------- *
 *
 *   This program is free software; you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation; either version 2 of the License, or
 *   (at your option) any later version.
 *
 **************************************************************************/
#include "qgssimdutils.h"

#ifdef __AVX__
#include <immintrin.h>
#endif

#ifdef __SSE4_1__
#include <smmintrin.h>
#endif

#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

#include <malloc.h>
#include <memory>
#include <cmath>

// Static member initialization
bool QgsSimdUtils::sAvxSupported = false;
bool QgsSimdUtils::sAvx2Supported = false;
bool QgsSimdUtils::sSse41Supported = false;
bool QgsSimdUtils::sNeonSupported = false;

// CPU feature detection
#ifdef _WIN32
#include <intrin.h>
static void cpuid( int32_t out[4], int32_t x )
{
  __cpuidex( out, x, 0 );
}
#elif __GNUC__ || __clang__
#include <cpuid.h>
static void cpuid( int32_t out[4], int32_t x )
{
  __cpuid_count( x, 0, out[0], out[1], out[2], out[3] );
}
#endif

static bool hasCpuFeature( int leaf, int subleaf, int bit )
{
  int32_t cpuInfo[4];
  cpuid( cpuInfo, leaf );
  return ( cpuInfo[subleaf] & ( 1 << bit ) ) != 0;
}

bool QgsSimdUtils::hasAvxSupport()
{
  // AVX requires OSXSAVE support
  return hasCpuFeature( 1, 2, 28 ) && hasCpuFeature( 1, 2, 27 ); // AVX + OSXSAVE
}

bool QgsSimdUtils::hasAvx2Support()
{
  int32_t cpuInfo[4];
  cpuid( cpuInfo, 7 );
  return ( cpuInfo[1] & ( 1 << 5 ) ) != 0; // AVX2
}

bool QgsSimdUtils::hasSse41Support()
{
  return hasCpuFeature( 1, 2, 19 ); // SSE4.1
}

bool QgsSimdUtils::hasNeonSupport()
{
#if defined(__ARM_NEON) || defined(__ARM_NEON__)
  return true;
#else
  return false;
#endif
}

// Public interface
bool QgsSimdUtils::avxSupported()
{
  static bool initialized = false;
  if ( !initialized )
  {
    sAvxSupported = hasAvxSupport();
    initialized = true;
  }
  return sAvxSupported;
}

bool QgsSimdUtils::avx2Supported()
{
  static bool initialized = false;
  if ( !initialized )
  {
    sAvx2Supported = hasAvx2Support();
    initialized = true;
  }
  return sAvx2Supported;
}

bool QgsSimdUtils::sse41Supported()
{
  static bool initialized = false;
  if ( !initialized )
  {
    sSse41Supported = hasSse41Support();
    initialized = true;
  }
  return sSse41Supported;
}

bool QgsSimdUtils::neonSupported()
{
  static bool initialized = false;
  if ( !initialized )
  {
    sNeonSupported = hasNeonSupport();
    initialized = true;
  }
  return sNeonSupported;
}

// AVX implementations
void QgsSimdUtils::addFloatAvx( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8; // AVX processes 8 floats at once
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 va = _mm256_load_ps( &a[i] );
    __m256 vb = _mm256_load_ps( &b[i] );
    __m256 vresult = _mm256_add_ps( va, vb );
    _mm256_store_ps( &result[i], vresult );
  }

  // Handle remaining elements
  for ( ; i < count; ++i )
  {
    result[i] = a[i] + b[i];
  }
#else
  // Fallback to scalar implementation
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = a[i] + b[i];
  }
#endif
}

void QgsSimdUtils::multiplyFloatAvx( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 va = _mm256_load_ps( &a[i] );
    __m256 vb = _mm256_load_ps( &b[i] );
    __m256 vresult = _mm256_mul_ps( va, vb );
    _mm256_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = a[i] * b[i];
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = a[i] * b[i];
  }
#endif
}

void QgsSimdUtils::sqrtFloatAvx( float *result, const float *input, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 vinput = _mm256_load_ps( &input[i] );
    __m256 vresult = _mm256_sqrt_ps( vinput );
    _mm256_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = std::sqrt( input[i] );
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = std::sqrt( input[i] );
  }
#endif
}

void QgsSimdUtils::minFloatAvx( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 va = _mm256_load_ps( &a[i] );
    __m256 vb = _mm256_load_ps( &b[i] );
    __m256 vresult = _mm256_min_ps( va, vb );
    _mm256_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = std::min( a[i], b[i] );
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = std::min( a[i], b[i] );
  }
#endif
}

void QgsSimdUtils::maxFloatAvx( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 va = _mm256_load_ps( &a[i] );
    __m256 vb = _mm256_load_ps( &b[i] );
    __m256 vresult = _mm256_max_ps( va, vb );
    _mm256_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = std::max( a[i], b[i] );
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = std::max( a[i], b[i] );
  }
#endif
}

void QgsSimdUtils::absFloatAvx( float *result, const float *input, std::size_t count )
{
#ifdef __AVX__
  const std::size_t vectorSize = 8;
  std::size_t i = 0;
  const __m256 signMask = _mm256_set1_ps( -0.0f ); // Mask to flip sign bit

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m256 vinput = _mm256_load_ps( &input[i] );
    __m256 vresult = _mm256_andnot_ps( signMask, vinput );
    _mm256_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = std::abs( input[i] );
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = std::abs( input[i] );
  }
#endif
}

// SSE implementations
void QgsSimdUtils::addFloatSse( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __SSE4_1__
  const std::size_t vectorSize = 4; // SSE processes 4 floats at once
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m128 va = _mm_load_ps( &a[i] );
    __m128 vb = _mm_load_ps( &b[i] );
    __m128 vresult = _mm_add_ps( va, vb );
    _mm_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = a[i] + b[i];
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = a[i] + b[i];
  }
#endif
}

void QgsSimdUtils::multiplyFloatSse( float *result, const float *a, const float *b, std::size_t count )
{
#ifdef __SSE4_1__
  const std::size_t vectorSize = 4;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m128 va = _mm_load_ps( &a[i] );
    __m128 vb = _mm_load_ps( &b[i] );
    __m128 vresult = _mm_mul_ps( va, vb );
    _mm_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = a[i] * b[i];
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = a[i] * b[i];
  }
#endif
}

void QgsSimdUtils::sqrtFloatSse( float *result, const float *input, std::size_t count )
{
#ifdef __SSE4_1__
  const std::size_t vectorSize = 4;
  std::size_t i = 0;

  for ( ; i + vectorSize <= count; i += vectorSize )
  {
    __m128 vinput = _mm_load_ps( &input[i] );
    __m128 vresult = _mm_sqrt_ps( vinput );
    _mm_store_ps( &result[i], vresult );
  }

  for ( ; i < count; ++i )
  {
    result[i] = std::sqrt( input[i] );
  }
#else
  for ( std::size_t i = 0; i < count; ++i )
  {
    result[i] = std::sqrt( input[i] );
  }
#endif
}

// High-level raster operations
void QgsSimdUtils::rasterAdd( float *result, const float *raster1, const float *raster2,
                             int width, int height, float nodata )
{
  const std::size_t totalPixels = static_cast<std::size_t>( width ) * height;

  // Use AVX if available, otherwise SSE, otherwise scalar
  if ( avxSupported() )
  {
    addFloatAvx( result, raster1, raster2, totalPixels );
  }
  else if ( sse41Supported() )
  {
    addFloatSse( result, raster1, raster2, totalPixels );
  }
  else
  {
    // Scalar fallback with nodata handling
    for ( std::size_t i = 0; i < totalPixels; ++i )
    {
      if ( raster1[i] == nodata || raster2[i] == nodata )
      {
        result[i] = nodata;
      }
      else
      {
        result[i] = raster1[i] + raster2[i];
      }
    }
  }
}

void QgsSimdUtils::rasterMultiply( float *result, const float *raster1, const float *raster2,
                                  int width, int height, float nodata )
{
  const std::size_t totalPixels = static_cast<std::size_t>( width ) * height;

  if ( avxSupported() )
  {
    multiplyFloatAvx( result, raster1, raster2, totalPixels );
  }
  else if ( sse41Supported() )
  {
    multiplyFloatSse( result, raster1, raster2, totalPixels );
  }
  else
  {
    // Scalar fallback with nodata handling
    for ( std::size_t i = 0; i < totalPixels; ++i )
    {
      if ( raster1[i] == nodata || raster2[i] == nodata )
      {
        result[i] = nodata;
      }
      else
      {
        result[i] = raster1[i] * raster2[i];
      }
    }
  }
}

// Memory management
void *QgsSimdUtils::alignedAlloc( std::size_t size, std::size_t alignment )
{
#if defined(_WIN32)
  return _aligned_malloc( size, alignment );
#elif defined(__APPLE__)
  void *ptr = nullptr;
  posix_memalign( &ptr, alignment, size );
  return ptr;
#else
  return aligned_alloc( alignment, size );
#endif
}

void QgsSimdUtils::alignedFree( void *ptr )
{
#if defined(_WIN32)
  _aligned_free( ptr );
#else
  free( ptr );
#endif
}
