/***************************************************************************
  qgsmaprenderercache.cpp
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

#include "qgsmaprenderercache.h"
#include "moc_qgsmaprenderercache.cpp"

#include "qgsmaplayer.h"
#include "qgsmaplayerlistutils_p.h"
#include "qgsgeometry.h"

#include <QImage>
#include <QPainter>
#include <algorithm>
#include <QOpenGLFramebufferObject>

QgsMapRendererCache::QgsMapRendererCache()
{
  clear();
}

void QgsMapRendererCache::clear()
{
  QMutexLocker lock( &mMutex );
  clearInternal();
}

void QgsMapRendererCache::clearInternal()
{
  mExtent.setNull();
  mScale = 0;

  // make sure we are disconnected from all layers
  for ( const QgsWeakMapLayerPointer &layer : std::as_const( mConnectedLayers ) )
  {
    if ( layer.data() )
    {
      disconnect( layer.data(), &QgsMapLayer::repaintRequested, this, &QgsMapRendererCache::layerRequestedRepaint );
      disconnect( layer.data(), &QgsMapLayer::willBeDeleted, this, &QgsMapRendererCache::layerRequestedRepaint );
    }
  }
  mCachedImages.clear();
  mConnectedLayers.clear();
}

void QgsMapRendererCache::dropUnusedConnections()
{
  QSet< QgsWeakMapLayerPointer > stillDepends = dependentLayers();
  const QSet< QgsWeakMapLayerPointer > disconnects = mConnectedLayers.subtract( stillDepends );
  for ( const QgsWeakMapLayerPointer &layer : disconnects )
  {
    if ( layer.data() )
    {
      disconnect( layer.data(), &QgsMapLayer::repaintRequested, this, &QgsMapRendererCache::layerRequestedRepaint );
      disconnect( layer.data(), &QgsMapLayer::willBeDeleted, this, &QgsMapRendererCache::layerRequestedRepaint );
    }
  }

  mConnectedLayers = stillDepends;
}

QSet<QgsWeakMapLayerPointer > QgsMapRendererCache::dependentLayers() const
{
  QSet< QgsWeakMapLayerPointer > result;
  QMap<QString, CacheParameters>::const_iterator it = mCachedImages.constBegin();
  for ( ; it != mCachedImages.constEnd(); ++it )
  {
    const auto dependentLayers { it.value().dependentLayers };
    for ( const QgsWeakMapLayerPointer &l : dependentLayers )
    {
      if ( l.data() )
        result << l;
    }
  }
  return result;
}

bool QgsMapRendererCache::init( const QgsRectangle &extent, double scale )
{
  QMutexLocker lock( &mMutex );

  // check whether the params are the same
  if ( extent == mExtent &&
       qgsDoubleNear( scale, mScale ) )
    return true;

  clearInternal();

  // set new params
  mExtent = extent;
  mScale = scale;
  mMtp = QgsMapToPixel::fromScale( scale, Qgis::DistanceUnit::Unknown );

  return false;
}

bool QgsMapRendererCache::updateParameters( const QgsRectangle &extent, const QgsMapToPixel &mtp )
{
  QMutexLocker lock( &mMutex );

  // check whether the params are the same
  if ( extent == mExtent &&
       mtp.transform() == mMtp.transform() )
    return true;

  // set new params

  mExtent = extent;
  mScale = 1.0;
  mMtp = mtp;

  return false;
}

void QgsMapRendererCache::setCacheImage( const QString &cacheKey, const QImage &image, const QList<QgsMapLayer *> &dependentLayers )
{
  QMutexLocker lock( &mMutex );

  QgsRectangle extent = mExtent;
  QgsMapToPixel mapToPixel = mMtp;

  lock.unlock();
  setCacheImageWithParameters( cacheKey, image, extent, mapToPixel, dependentLayers );
}

void QgsMapRendererCache::setCacheImageWithParameters( const QString &cacheKey, const QImage &image, const QgsRectangle &extent, const QgsMapToPixel &mapToPixel, const QList<QgsMapLayer *> &dependentLayers )
{
  QMutexLocker lock( &mMutex );

  if ( extent != mExtent || mapToPixel != mMtp )
  {
    auto it = mCachedImages.constFind( cacheKey );
    if ( it != mCachedImages.constEnd() )
    {
      // if the specified extent or map to pixel differs from the current cache parameters, AND
      // there's an existing cached image with parameters which DO match the current cache parameters,
      // then we leave the existing image intact and discard the one with non-matching parameters
      if ( it->cachedExtent == mExtent && it->cachedMtp == mMtp )
        return;
    }
  }

  CacheParameters params;
  params.cachedImage = image;
  params.cachedExtent = extent;
  params.cachedMtp = mapToPixel;

  // connect to the layer to listen to layer's repaintRequested() signals
  for ( QgsMapLayer *layer : dependentLayers )
  {
    if ( layer )
    {
      params.dependentLayers << layer;
      if ( !mConnectedLayers.contains( QgsWeakMapLayerPointer( layer ) ) )
      {
        connect( layer, &QgsMapLayer::repaintRequested, this, &QgsMapRendererCache::layerRequestedRepaint );
        connect( layer, &QgsMapLayer::willBeDeleted, this, &QgsMapRendererCache::layerRequestedRepaint );
        mConnectedLayers << layer;
      }
    }
  }

  mCachedImages[cacheKey] = params;
}

bool QgsMapRendererCache::hasCacheImage( const QString &cacheKey ) const
{
  QMutexLocker lock( &mMutex );

  auto it = mCachedImages.constFind( cacheKey );
  if ( it != mCachedImages.constEnd() )
  {
    const CacheParameters &params = it.value();
    return ( params.cachedExtent == mExtent &&
             params.cachedMtp.transform() == mMtp.transform() );
  }
  else
  {
    return false;
  }
}

bool QgsMapRendererCache::hasAnyCacheImage( const QString &cacheKey, double minimumScaleThreshold, double maximumScaleThreshold ) const
{
  auto it = mCachedImages.constFind( cacheKey );
  if ( it != mCachedImages.constEnd() )
  {
    const CacheParameters &params = it.value();

    // check if cached image is outside desired scale range
    if ( minimumScaleThreshold != 0 && mMtp.mapUnitsPerPixel() < params.cachedMtp.mapUnitsPerPixel() * minimumScaleThreshold )
      return false;
    if ( maximumScaleThreshold != 0 && mMtp.mapUnitsPerPixel() > params.cachedMtp.mapUnitsPerPixel() * maximumScaleThreshold )
      return false;

    return true;
  }
  else
  {
    return false;
  }
}

QImage QgsMapRendererCache::cacheImage( const QString &cacheKey ) const
{
  QMutexLocker lock( &mMutex );
  return mCachedImages.value( cacheKey ).cachedImage;
}

static QPointF _transform( const QgsMapToPixel &mtp, const QgsPointXY &point, double scale )
{
  qreal x = point.x(), y = point.y();
  mtp.transformInPlace( x, y );
  return QPointF( x, y ) * scale;
}

QImage QgsMapRendererCache::transformedCacheImage( const QString &cacheKey, const QgsMapToPixel &mtp ) const
{
  QMutexLocker lock( &mMutex );
  const CacheParameters params = mCachedImages.value( cacheKey );

  if ( params.cachedExtent == mExtent &&
       mtp.transform() == mMtp.transform() )
  {
    return params.cachedImage;
  }
  else
  {
    // no not use cache when the canvas rotation just changed
    // https://github.com/qgis/QGIS/issues/41360
    if ( !qgsDoubleNear( mtp.mapRotation(), params.cachedMtp.mapRotation() ) )
      return QImage();

    QgsRectangle intersection = mExtent.intersect( params.cachedExtent );
    if ( intersection.isNull() )
      return QImage();

    // Calculate target rect
    const QPointF ulT = _transform( mtp, QgsPointXY( intersection.xMinimum(), intersection.yMaximum() ), 1.0 );
    const QPointF lrT = _transform( mtp, QgsPointXY( intersection.xMaximum(), intersection.yMinimum() ), 1.0 );
    const QRectF targetRect( ulT.x(), ulT.y(), lrT.x() - ulT.x(), lrT.y() - ulT.y() );

    // Calculate source rect
    const QPointF ulS = _transform( params.cachedMtp, QgsPointXY( intersection.xMinimum(), intersection.yMaximum() ),  params.cachedImage.devicePixelRatio() );
    const QPointF lrS = _transform( params.cachedMtp, QgsPointXY( intersection.xMaximum(), intersection.yMinimum() ),  params.cachedImage.devicePixelRatio() );
    const QRectF sourceRect( ulS.x(), ulS.y(), lrS.x() - ulS.x(), lrS.y() - ulS.y() );

    // Draw image
    QImage ret( params.cachedImage.size(), params.cachedImage.format() );
    ret.setDevicePixelRatio( params.cachedImage.devicePixelRatio() );
    ret.setDotsPerMeterX( params.cachedImage.dotsPerMeterX() );
    ret.setDotsPerMeterY( params.cachedImage.dotsPerMeterY() );
    ret.fill( Qt::transparent );
    QPainter painter;
    painter.begin( &ret );
    painter.drawImage( targetRect, params.cachedImage, sourceRect );
    painter.end();
    return ret;
  }
}

QList< QgsMapLayer * > QgsMapRendererCache::dependentLayers( const QString &cacheKey ) const
{
  auto it = mCachedImages.constFind( cacheKey );
  if ( it != mCachedImages.constEnd() )
  {
    return _qgis_listQPointerToRaw( ( *it ).dependentLayers );
  }
  return QList< QgsMapLayer * >();
}


void QgsMapRendererCache::layerRequestedRepaint()
{
  QgsMapLayer *layer = qobject_cast<QgsMapLayer *>( sender() );
  invalidateCacheForLayer( layer );
}

void QgsMapRendererCache::invalidateCacheForLayer( QgsMapLayer *layer )
{
  if ( !layer )
    return;

  QMutexLocker lock( &mMutex );

  // check through all cached images to clear any which depend on this layer
  QMap<QString, CacheParameters>::iterator it = mCachedImages.begin();
  for ( ; it != mCachedImages.end(); )
  {
    if ( !it.value().dependentLayers.contains( layer ) )
    {
      ++it;
      continue;
    }

    it = mCachedImages.erase( it );
  }
  dropUnusedConnections();
}

void QgsMapRendererCache::clearCacheImage( const QString &cacheKey )
{
  QMutexLocker lock( &mMutex );

  mCachedImages.remove( cacheKey );
  dropUnusedConnections();
}

// FBO cache implementation

void QgsMapRendererCache::setCacheFbo(const QString &cacheKey, QOpenGLFramebufferObject *fbo, const QList<QgsMapLayer *> &dependentLayers)
{
  QMutexLocker lock(&mMutex);

  CacheParameters params;
  params.cachedFbo = fbo;
  params.cachedExtent = mExtent;
  params.cachedMtp = mMtp;

  // connect to the layer to listen to layer's repaintRequested() signals
  for (QgsMapLayer *layer : dependentLayers) {
    if (layer) {
      params.dependentLayers << layer;
      if (!mConnectedLayers.contains(QgsWeakMapLayerPointer(layer))) {
        connect(layer, &QgsMapLayer::repaintRequested, this, &QgsMapRendererCache::layerRequestedRepaint);
        connect(layer, &QgsMapLayer::willBeDeleted, this, &QgsMapRendererCache::layerRequestedRepaint);
        mConnectedLayers << layer;
      }
    }
  }

  mCachedImages[cacheKey] = params;
}

bool QgsMapRendererCache::hasCacheFbo(const QString &cacheKey) const
{
  QMutexLocker lock(&mMutex);
  auto it = mCachedImages.constFind(cacheKey);
  return (it != mCachedImages.constEnd() && it.value().cachedFbo);
}

QOpenGLFramebufferObject* QgsMapRendererCache::cacheFbo(const QString &cacheKey)
{
  QMutexLocker lock(&mMutex);
  auto it = mCachedImages.constFind(cacheKey);
  return (it != mCachedImages.constEnd()) ? it.value().cachedFbo : nullptr;
}

QMap<QString, QOpenGLFramebufferObject*> QgsMapRendererCache::cachedFbos() const
{
  QMutexLocker lock(&mMutex);
  QMap<QString, QOpenGLFramebufferObject*> fbos;
  for (auto it = mCachedImages.constBegin(); it != mCachedImages.constEnd(); ++it) {
    if (it.value().cachedFbo) {
      fbos.insert(it.key(), it.value().cachedFbo);
    }
  }
  return fbos;
}

// Enhanced vector layer caching implementation

void QgsMapRendererCache::setVectorTile(const QString &layerId, const QString &tileId,
                                        const QImage &image, const QgsRectangle &extent,
                                        const QList<QgsMapLayer *> &dependentLayers)
{
  QMutexLocker lock(&mMutex);

  // Get or create vector cache entry
  auto &entry = mVectorCache[layerId];
  for (QgsMapLayer *layer : dependentLayers) {
    if (!entry.dependentLayers.contains(layer)) {
      entry.dependentLayers.append(layer);
    }
  }

  // Create new tile
  QgsVectorTile tile;
  tile.tileId = tileId;
  tile.image = image;
  tile.extent = extent;
  tile.scale = mMtp.mapUnitsPerPixel();

  // Remove existing tile with same ID if present
  entry.tiles.erase(std::remove_if(entry.tiles.begin(), entry.tiles.end(),
                                  [tileId](const QgsVectorTile& t) { return t.tileId == tileId; }),
                   entry.tiles.end());

  // Add new tile
  entry.tiles.append(tile);

  // Connect to layer signals for invalidation
  for (QgsMapLayer *layer : dependentLayers) {
    if (layer && !mConnectedLayers.contains(QgsWeakMapLayerPointer(layer))) {
      connect(layer, &QgsMapLayer::repaintRequested, this, &QgsMapRendererCache::layerRequestedRepaint);
      mConnectedLayers << layer;

      // Connect to vector layer specific signals if it's a vector layer
      if (QgsVectorLayer *vectorLayer = qobject_cast<QgsVectorLayer*>(layer)) {
        connect(vectorLayer, &QgsVectorLayer::attributeValueChanged, this, &QgsMapRendererCache::onVectorLayerAttributeValueChanged);
        connect(vectorLayer, &QgsVectorLayer::geometryChanged, this, &QgsMapRendererCache::onVectorLayerGeometryChanged);
        connect(vectorLayer, &QgsVectorLayer::featureAdded, this, &QgsMapRendererCache::onVectorLayerFeatureAdded);
        connect(vectorLayer, &QgsVectorLayer::featureDeleted, this, &QgsMapRendererCache::onVectorLayerFeatureDeleted);
      }
    }
  }
}

QVector<QgsMapRendererCache::QgsVectorTile> QgsMapRendererCache::getOverlappingTiles(const QString &layerId, const QgsRectangle &viewportExtent)
{
  QMutexLocker lock(&mMutex);
  QVector<QgsVectorTile> overlappingTiles;

  auto it = mVectorCache.constFind(layerId);
  if (it == mVectorCache.constEnd()) {
    return overlappingTiles;
  }

  const VectorCacheEntry &entry = it.value();
  for (const QgsVectorTile &tile : entry.tiles) {
    if (tile.extent.intersects(viewportExtent)) {
      overlappingTiles.append(tile);
    }
  }

  return overlappingTiles;
}

void QgsMapRendererCache::invalidateVectorRegions(const QString &layerId, const QVector<QgsRectangle> &dirtyRegions)
{
  QMutexLocker lock(&mMutex);

  auto it = mVectorCache.find(layerId);
  if (it == mVectorCache.end()) {
    return;
  }

  VectorCacheEntry &entry = it.value();

  // Remove tiles that overlap with dirty regions
  entry.tiles.erase(std::remove_if(entry.tiles.begin(), entry.tiles.end(),
    [&dirtyRegions](const QgsVectorTile& tile) {
      for (const QgsRectangle &dirtyRect : dirtyRegions) {
        if (tile.extent.intersects(dirtyRect)) {
          return true;
        }
      }
      return false;
    }), entry.tiles.end());

  // Add dirty regions to entry for tracking
  for (const QgsRectangle &dirtyRect : dirtyRegions) {
    if (!entry.dirtyRegions.contains(dirtyRect)) {
      entry.dirtyRegions.append(dirtyRect);
    }
  }
}

QImage QgsMapRendererCache::getLowResPreview(const QString &layerId, double targetScale, const QgsRectangle &extent)
{
  QMutexLocker lock(&mMutex);

  auto it = mVectorCache.find(layerId);
  if (it == mVectorCache.end()) {
    return QImage();
  }

  VectorCacheEntry &entry = it.value();

  // Check if we have a cached high-res image for a similar scale
  if (!entry.highResImage.isNull() && qgsDoubleNear(entry.lastScale, targetScale, targetScale * 0.1)) {
    // Scale down for preview if needed
    if (entry.lastScale > targetScale) {
      return entry.highResImage.scaled(extent.width() / mMtp.mapUnitsPerPixel(),
                                      extent.height() / mMtp.mapUnitsPerPixel(),
                                      Qt::KeepAspectRatio, Qt::SmoothTransformation);
    } else {
      return entry.highResImage;
    }
  }

  // Check if we already have a low-res preview
  if (!entry.lowResPreview.isNull()) {
    return entry.lowResPreview;
  }

  // Create low-res preview by combining available tiles
  QImage combinedImage(static_cast<int>(extent.width() / mMtp.mapUnitsPerPixel()),
                      static_cast<int>(extent.height() / mMtp.mapUnitsPerPixel()),
                      QImage::Format_ARGB32_Premultiplied);
  combinedImage.fill(Qt::transparent);

  QPainter painter(&combinedImage);
  for (const QgsVectorTile &tile : entry.tiles) {
    if (tile.extent.intersects(extent)) {
      // Scale tile if needed and draw
      QImage scaledTile = tile.image.scaled(tile.image.width() / 2, tile.image.height() / 2,
                                          Qt::KeepAspectRatio, Qt::FastTransformation);

      // Calculate position
      double x = (tile.extent.xMinimum() - extent.xMinimum()) / mMtp.mapUnitsPerPixel();
      double y = (extent.yMaximum() - tile.extent.yMaximum()) / mMtp.mapUnitsPerPixel();

      painter.drawImage(static_cast<int>(x), static_cast<int>(y), scaledTile);
    }
  }
  painter.end();

  entry.lowResPreview = combinedImage;
  return combinedImage;
}

void QgsMapRendererCache::scheduleHighResRender(const QString &layerId, double targetScale, const QgsRectangle &extent)
{
  // This would schedule a background task to render high-quality image
  // For now, we'll mark that high-res rendering is needed
  QMutexLocker lock(&mMutex);

  auto it = mVectorCache.find(layerId);
  if (it != mVectorCache.end()) {
    // Clear low-res preview to show that high-res is being prepared
    it.value().lastScale = targetScale;
    // In a real implementation, this would trigger a background rendering task
  }
}

void QgsMapRendererCache::onVectorLayerAttributeValueChanged(qint64 fid, int field, const QVariant &value)
{
  Q_UNUSED(value)

  // Invalidate cache for affected regions
  // This is a simplified implementation - in practice you'd need to
  // determine the actual geometry region affected by this attribute change

  QgsVectorLayer *layer = qobject_cast<QgsVectorLayer*>(sender());
  if (layer) {
    // For attribute changes, invalidate the feature's bounding box area
    QVector<QgsRectangle> dirtyRegions;
    dirtyRegions.append(layer->boundingBoxOfSelected()); // This is approximate

    invalidateVectorRegions(layer->id(), dirtyRegions);
  }
}

void QgsMapRendererCache::onVectorLayerGeometryChanged(qint64 fid, const QgsGeometry &geometry)
{
  // Invalidate the area covered by the changed geometry
  QgsVectorLayer *layer = qobject_cast<QgsVectorLayer*>(sender());
  if (!layer) return;

  QVector<QgsRectangle> dirtyRegions;
  if (geometry.isEmpty()) {
    // If geometry was deleted/cleared, invalidate entire cache for the layer
    invalidateCacheForLayer(layer);
  } else {
    dirtyRegions.append(geometry.boundingBox());
    invalidateVectorRegions(layer->id(), dirtyRegions);
  }
}

void QgsMapRendererCache::onVectorLayerFeatureAdded(qint64 fid)
{
  // For new features, we don't know the geometry yet, so clear entire cache for the layer
  QgsVectorLayer *layer = qobject_cast<QgsVectorLayer*>(sender());
  if (layer) {
    invalidateCacheForLayer(layer);
  }
}

void QgsMapRendererCache::onVectorLayerFeatureDeleted(qint64 fid)
{
  // For deleted features, the region was already invalidated by geometry changed signal
  // This is just a backup
  onVectorLayerFeatureAdded(fid);
}
