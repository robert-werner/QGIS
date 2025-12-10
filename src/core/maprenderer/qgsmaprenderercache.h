/***************************************************************************
  qgsmaprenderercache.h
  --------------------------------------
  Date                 : December 2013
  Copyright            : (C) 2013 by Martin Dobias
  Email                : wonder dot sk at gmail dot com
 ***************************************************************************
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 ***************************************************************************/

#ifndef QGSMAPRENDERERCACHE_H
#define QGSMAPRENDERERCACHE_H

#include "qgis_core.h"
#include <QMap>
#include <QImage>
#include <QMutex>
#include <QOpenGLFramebufferObject>
#ifdef _OPENMP
#include <omp.h>
#endif

#include "qgsrectangle.h"
#include "qgsmaplayer.h"
#include "qgsmaptopixel.h"
#include "qgscoordinatetransform.h"
#include "qgsvectorlayer.h"


/**
 * \ingroup core
 * \brief Responsible for keeping a cache of rendered images resulting from
 * a map rendering job.
 *
 * Once a job has a rendered image stored in the cache (using setCacheImage(...)),
 * the cache listens to repaintRequested() signals from dependent layers.
 * If triggered, the cache removes the rendered image (and disconnects from the
 * layers).
 *
 * When user pans/zooms the canvas, the cache is also used in rendering period
 * for particular layers between the first render update and the moment the layer
 * actually has partially rendered something in the resulting image.
 *
 * The class is thread-safe (multiple classes can access the same instance safely).
 *
 */
class CORE_EXPORT QgsMapRendererCache : public QObject
{
    Q_OBJECT
  public:

    /**
     * Flags for cache storage modes
     */
    enum CacheMode
    {
      ImageCache = 0,  //!< Traditional QImage cache (default)
      TextureCache = 1 //!< GPU FBO texture cache (experimental)
    };

    /**
     * Returns the current cache mode.
     */
    CacheMode cacheMode() const { return mCacheMode; }

    /**
     * Sets the cache mode. This should be called before any caching operations.
     */
    void setCacheMode(CacheMode mode) { mCacheMode = mode; }

    /**
     * Sets the cached FBO texture for a particular \a cacheKey.
     *
     * Used for GPU-accelerated caching with mipmapping support.
     * The FBO should contain the rendered layer content.
     */
    void setCacheFbo(const QString &cacheKey, QOpenGLFramebufferObject *fbo,
                    const QList<QgsMapLayer *> &dependentLayers = QList<QgsMapLayer *>());

    /**
     * Returns TRUE if the cache contains an FBO texture with the specified \a cacheKey.
     */
    bool hasCacheFbo(const QString &cacheKey) const;

    /**
     * Returns the cached FBO texture for the specified \a cacheKey.
     * Returns nullptr if not cached.
     */
    QOpenGLFramebufferObject *cacheFbo(const QString &cacheKey);

    /**
     * Returns all cached FBO textures for mipmapped level access.
     */
    QMap<QString, QOpenGLFramebufferObject*> cachedFbos() const;

    QgsMapRendererCache();

    /**
     * Invalidates the cache contents, clearing all cached images.
     * \see clearCacheImage()
     */
    void clear();

    /**
     * Initialize cache: sets extent and scale parameters and clears the cache if any
     * parameters have changed since last initialization.
     *
     * \returns flag whether the parameters are the same as last time
     * \deprecated QGIS 3.18. Will be removed in QGIS 4.0. Use the updateParameters() and clear().
     */
    Q_DECL_DEPRECATED bool init( const QgsRectangle &extent, double scale ) SIP_DEPRECATED;

    /**
     * Sets extent and scale parameters
     *
     * \returns flag whether the parameters are the same as last time
     *
     * \since QGIS 3.18
     */
    bool updateParameters( const QgsRectangle &extent, const QgsMapToPixel &mtp );

    /**
     * Set the cached \a image for a particular \a cacheKey, using the current cache parameters.
     *
     * The \a cacheKey usually matches the QgsMapLayer::id() which the image is a render of.
     *
     * A list of \a dependentLayers should be passed containing all layer
     * on which this cache image is dependent. If any of these layers triggers a
     * repaint then the cache image will be cleared.
     *
     * \see setCacheImageWithParameters()
     * \see cacheImage()
     */
    void setCacheImage( const QString &cacheKey, const QImage &image, const QList< QgsMapLayer * > &dependentLayers = QList< QgsMapLayer * >() );

    /**
     * Set the cached \a image for a particular \a cacheKey, using a specific \a extent and \a mapToPixel
     * (which may differ from the current cache parameters).
     *
     * The \a cacheKey usually matches the QgsMapLayer::id() which the image is a render of.
     *
     * A list of \a dependentLayers should be passed containing all layer
     * on which this cache image is dependent. If any of these layers triggers a
     * repaint then the cache image will be cleared.
     *
     * \see cacheImage()
     * \since QGIS 3.18
     */
    void setCacheImageWithParameters( const QString &cacheKey,
                                      const QImage &image,
                                      const QgsRectangle &extent,
                                      const QgsMapToPixel &mapToPixel,
                                      const QList< QgsMapLayer * > &dependentLayers = QList< QgsMapLayer * >() );

    /**
     * Returns TRUE if the cache contains an image with the specified \a cacheKey
     * that has the same extent and scale as the cache's global extent and scale
     *
     * \see cacheImage()
     */
    bool hasCacheImage( const QString &cacheKey ) const;

    /**
     * Returns TRUE if the cache contains an image with the specified \a cacheKey
     * with any cache's parameters (extent and scale)
     *
     * The optional \a minimumScaleThreshold and \a maximumScaleThreshold arguments can be used to
     * specify a range of acceptable cached scales vs current cache scale parameter. E.g. if the
     * \a minimumScaleThreshold is 0.5 and \a maximumScaleThreshold is 2.0, then only cached images
     * with a scale between 0.5 * current cache scale and 2.0 * current cache scale will be considered.
     *
     * \see transformedCacheImage()
     *
     * \since QGIS 3.18
     */
    bool hasAnyCacheImage( const QString &cacheKey, double minimumScaleThreshold = 0, double maximumScaleThreshold = 0 ) const;

    /**
     * Returns the cached image for the specified \a cacheKey. The \a cacheKey usually
     * matches the QgsMapLayer::id() which the image is a render of.
     * Returns a null image if it is not cached.
     * \see setCacheImage()
     * \see hasCacheImage()
     */
    QImage cacheImage( const QString &cacheKey ) const;

    /**
     * Returns the cached image for the specified \a cacheKey transformed
     * to the particular extent and scale.
     *
     * The \a cacheKey usually matches the QgsMapLayer::id() which
     * the image is a render of.
     * Returns a null image if it is not cached.
     *
     * \see hasAnyCacheImage()
     *
     * \since QGIS 3.18
     */
    QImage transformedCacheImage( const QString &cacheKey, const QgsMapToPixel &mtp ) const;

    /**
     * Returns a list of map layers on which an image in the cache depends.
     */
    QList< QgsMapLayer * > dependentLayers( const QString &cacheKey ) const;

    /**
     * Removes an image from the cache with matching \a cacheKey.
     * \see clear()
     */
    void clearCacheImage( const QString &cacheKey );

    /**
     * Invalidates cached images which relate to the specified map \a layer.
     *
     * \since QGIS 3.14
     */
    void invalidateCacheForLayer( QgsMapLayer *layer );

    /**
     * Enhanced vector layer caching methods for pan/zoom optimizations
     */

    /**
     * Data structure for vector tiles
     */
    struct QgsVectorTile
    {
      QString tileId;
      QImage image;
      QgsRectangle extent;
      double scale;
    };

    /**
     * Enhanced cache parameters for vector layers
     */
    struct VectorCacheEntry
    {
      QVector<QgsVectorTile> tiles;            // Tile-based cache for pan efficiency
      QImage lowResPreview;                    // Quick preview for zoom operations
      QImage highResImage;                     // Final high-quality
      QVector<QgsRectangle> dirtyRegions;      // Regions that need refreshing
      double lastScale;                        // Last rendered scale
      QList<QgsMapLayer *> dependentLayers;    // Vector layers this cache depends on
    };

    /**
     * Sets a cached tile for vector layer rendering. Tiles enable efficient pan operations.
     */
    void setVectorTile( const QString &layerId, const QString &tileId, const QImage &image,
                       const QgsRectangle &extent, const QList<QgsMapLayer *> &dependentLayers );

    /**
     * Returns cached tiles that overlap with the specified viewport extent.
     */
    QVector<QgsVectorTile> getOverlappingTiles( const QString &layerId, const QgsRectangle &viewportExtent );

    /**
     * Invalidates dirty regions for vector layer changes. More efficient than full cache clear.
     */
    void invalidateVectorRegions( const QString &layerId, const QVector<QgsRectangle> &dirtyRegions );

    /**
     * Creates or returns a low-resolution preview for zoom operations.
     */
    QImage getLowResPreview( const QString &layerId, double targetScale, const QgsRectangle &extent );

    /**
     * Schedules background rendering of high-quality image after showing low-res preview.
     */
    void scheduleHighResRender( const QString &layerId, double targetScale, const QgsRectangle &extent );

  private slots:
    //! Remove layer (that emitted the signal) from the cache
    void layerRequestedRepaint();

    //! Vector layer specific invalidation slots
    void onVectorLayerAttributeValueChanged(qint64 fid, int field, const QVariant &value);
    void onVectorLayerGeometryChanged(qint64 fid, const QgsGeometry &geometry);
    void onVectorLayerFeatureAdded(qint64 fid);
    void onVectorLayerFeatureDeleted(qint64 fid);

  private:

    struct CacheParameters
    {
      QImage cachedImage;
      QOpenGLFramebufferObject *cachedFbo = nullptr;  // Optional FBO for GPU caching
      QgsWeakMapLayerPointerList dependentLayers;
      QgsRectangle cachedExtent;
      QgsMapToPixel cachedMtp;
    };

    //! Invalidate cache contents (without locking)
    void clearInternal();

    //! Disconnects from layers we no longer care about
    void dropUnusedConnections();

    QSet< QgsWeakMapLayerPointer > dependentLayers() const;

    mutable QMutex mMutex;
    CacheMode mCacheMode = ImageCache;  // Cache mode (image vs texture)
    QgsRectangle mExtent;
    QgsMapToPixel mMtp;

    double mScale = -1.0; //DEPRECATED

    //! Map of cache key to cache parameters
    QMap<QString, CacheParameters> mCachedImages;
    //! List of all layers on which this cache is currently connected
    QSet< QgsWeakMapLayerPointer > mConnectedLayers;

    //! Enhanced vector layer cache for pan/zoom optimizations
    QMap<QString, VectorCacheEntry> mVectorCache;  // layerId -> VectorCacheEntry
};


#endif // QGSMAPRENDERERCACHE_H
