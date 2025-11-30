/* - qgsvectorprocessingutils.h ---------------------------------------- *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 **************************************************************************/

#ifndef QGSVECTORPROCESSINGUTILS_H
#define QGSVECTORPROCESSINGUTILS_H

#include "qgis_core.h"
#include <qglobal.h>
#include <qvector.h>
#include <qvariant.h>
#include <memory>

// Forward declarations
class QgsGeometry;
class QgsFeature;
class QgsPointXY;
class QgsVectorLayer;

/**
 * \brief SIMD-accelerated vector processing utilities.
 *
 * This header provides SIMD-accelerated functions for common vector
 * processing operations, including geometry transformations, spatial
 * queries, and vector overlay operations.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsVectorProcessingUtils
{
  public:
    /**
     * Enumeration of supported vector processing operations.
     */
    enum ProcessingOperation
    {
      GeometryTransform,    //!< Coordinate system transformations
      SpatialIndex,         //!< Spatial indexing operations
      OverlayOperations,    //!< Intersection, union, difference operations
      DistanceCalculations, //!< Distance and buffer calculations
      CentroidCalculation,  //!< Centroid computation
      AreaCalculation,      //!< Polygon area calculations
      BufferGeneration,     //!< Buffer generation operations
    };

    /**
     * Transforms coordinate arrays using SIMD acceleration.
     * \param xCoords Array of X coordinates (modified in-place)
     * \param yCoords Array of Y coordinates (modified in-place)
     * \param count Number of coordinate pairs
     * \param scaleX X coordinate scaling factor
     * \param scaleY Y coordinate scaling factor
     * \param offsetX X coordinate offset
     * \param offsetY Y coordinate offset
     */
    static void transformCoordinates( double *xCoords, double *yCoords, std::size_t count,
                                    double scaleX, double scaleY,
                                    double offsetX, double offsetY );

    /**
     * Calculates Euclidean distances between point pairs using SIMD.
     * \param distances Output distance array
     * \param x1 X coordinates of first points
     * \param y1 Y coordinates of first points
     * \param x2 X coordinates of second points
     * \param y2 Y coordinates of second points
     * \param count Number of point pairs
     */
    static void calculateDistances( double *distances,
                                   const double *x1, const double *y1,
                                   const double *x2, const double *y2,
                                   std::size_t count );

    /**
     * Performs bounding box intersection tests using SIMD.
     * \param results Boolean array indicating intersection results
     * \param minX1 Minimum X coordinates of first bboxes
     * \param minY1 Minimum Y coordinates of first bboxes
     * \param maxX1 Maximum X coordinates of first bboxes
     * \param maxY1 Maximum Y coordinates of first bboxes
     * \param minX2 Minimum X coordinates of second bboxes
     * \param minY2 Minimum Y coordinates of second bboxes
     * \param maxX2 Maximum X coordinates of second bboxes
     * \param maxY2 Maximum Y coordinates of second bboxes
     * \param count Number of bbox pairs to test
     */
    static void bboxIntersections( bool *results,
                                  const double *minX1, const double *minY1,
                                  const double *maxX1, const double *maxY1,
                                  const double *minX2, const double *minY2,
                                  const double *maxX2, const double *maxY2,
                                  std::size_t count );

    /**
     * Calculates centroids for polygon geometries using SIMD acceleration.
     * \param centroidX Output array for centroid X coordinates
     * \param centroidY Output array for centroid Y coordinates
     * \param geomX Arrays of geometry vertex X coordinates
     * \param geomY Arrays of geometry vertex Y coordinates
     * \param vertexCounts Array indicating number of vertices per geometry
     * \param geomCount Number of geometries to process
     */
    static void calculateCentroids( double *centroidX, double *centroidY,
                                   const QVector<const double *> &geomX,
                                   const QVector<const double *> &geomY,
                                   const QVector<int> &vertexCounts,
                                   std::size_t geomCount );

    /**
     * Calculates areas for polygon geometries using SIMD acceleration.
     * \param areas Output array for calculated areas
     * \param geomX Arrays of geometry vertex X coordinates
     * \param geomY Arrays of geometry vertex Y coordinates
     * \param vertexCounts Array indicating number of vertices per geometry
     * \param geomCount Number of geometries to process
     */
    static void calculateAreas( double *areas,
                               const QVector<const double *> &geomX,
                               const QVector<const double *> &geomY,
                               const QVector<int> &vertexCounts,
                               std::size_t geomCount );

    /**
     * Performs point-in-polygon tests using SIMD acceleration.
     * \param results Boolean array indicating containment results
     * \param testX X coordinates of test points
     * \param testY Y coordinates of test points
     * \param polyX Polygon vertex X coordinates
     * \param polyY Polygon vertex Y coordinates
     * \param vertexCount Number of polygon vertices
     * \param pointCount Number of test points
     */
    static void pointInPolygon( bool *results,
                               const double *testX, const double *testY,
                               const double *polyX, const double *polyY,
                               int vertexCount, std::size_t pointCount );

    /**
     * Sorts features by spatial proximity using SIMD-accelerated distance calculations.
     * \param features Array of features to sort
     * \param referencePoint Reference point for distance calculation
     * \param ascending TRUE for ascending order, FALSE for descending
     */
    static void sortFeaturesByDistance( QVector<QgsFeature> &features,
                                      const QgsPointXY &referencePoint,
                                      bool ascending = true );

    /**
     * Performs batch geometry simplification using SIMD acceleration.
     * \param simplified Output array for simplified geometries
     * \param input Input geometries
     * \param tolerance Simplification tolerance
     */
    static void simplifyGeometries( QVector<QgsGeometry> &simplified,
                                   const QVector<QgsGeometry> &input,
                                   double tolerance );

    /**
     * Calculates buffer distances for multiple points using SIMD.
     * \param buffered Output array for buffered points
     * \param points Input point coordinates
     * \param distances Buffer distances
     * \param count Number of points
     */
    static void bufferPoints( QVector<QgsGeometry> &buffered,
                             const QVector<QgsPointXY> &points,
                             const QVector<double> &distances );

    /**
     * Allocates memory aligned for SIMD operations.
     * \param size Size in bytes
     * \param alignment Alignment boundary (must be power of 2)
     * \return Aligned memory pointer
     */
    static void *alignedAlloc( std::size_t size, std::size_t alignment = 32 );

    /**
     * Frees memory allocated with alignedAlloc.
     * \param ptr Memory pointer to free
     */
    static void alignedFree( void *ptr );

  private:
    // SIMD operation implementations
    static void transformCoordinatesAvx( double *xCoords, double *yCoords, std::size_t count,
                                       double scaleX, double scaleY, double offsetX, double offsetY );
    static void transformCoordinatesSse( double *xCoords, double *yCoords, std::size_t count,
                                       double scaleX, double scaleY, double offsetX, double offsetY );

    static void calculateDistancesAvx( double *distances,
                                     const double *x1, const double *y1,
                                     const double *x2, const double *y2,
                                     std::size_t count );
    static void calculateDistancesSse( double *distances,
                                     const double *x1, const double *y1,
                                     const double *x2, const double *y2,
                                     std::size_t count );

    // CPU feature detection
    static bool avxSupported();
    static bool sse41Supported();
    static bool sAvxSupported;
    static bool sSse41Supported;

    // Helper functions for geometry operations
    static double calculatePolygonArea( const double *x, const double *y, int count );
    static void calculatePolygonCentroid( double &centX, double &centY,
                                        const double *x, const double *y, int count );
    static bool pointInPolygonWinding( double testX, double testY,
                                     const double *polyX, const double *polyY, int vertexCount );
};

#endif // QGSVECTORPROCESSINGUTILS_H
