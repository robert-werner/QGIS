/* - qgsmemorypool.h --------------------------------------------------- *
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 **************************************************************************/

#ifndef QGSMEMORYPOOL_H
#define QGSMEMORYPOOL_H

#include "qgis_core.h"
#include <qglobal.h>
#include <qvector.h>
#include <qmap.h>
#include <qmutex.h>
#include <memory>
#include <vector>
#include <deque>

/**
 * \brief Cache-aware memory pool for GIS processing operations.
 *
 * This class implements a memory pool optimized for GIS processing workloads,
 * providing aligned memory allocation, cache-friendly data structures, and
 * NUMA-aware memory management for multi-core processing.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsMemoryPool
{
  public:
    /**
     * Memory pool allocation strategies.
     */
    enum AllocationStrategy
    {
      FirstFit,           //!< Simple first-fit allocation
      BestFit,            //!< Best-fit allocation for minimal waste
      CacheAligned,       //!< Cache-line aligned allocation
      PageAligned,        //!< Page boundary aligned allocation (4KB)
      HugePage,           //!< Huge page allocation (2MB/1GB) when available
    };

    /**
     * Creates a memory pool with specified parameters.
     * \param initialSize Initial pool size in bytes
     * \param maxSize Maximum pool size (0 = unlimited)
     * \param alignment Memory alignment boundary
     * \param strategy Allocation strategy
     */
    explicit QgsMemoryPool( std::size_t initialSize = 64 * 1024 * 1024, // 64MB
                           std::size_t maxSize = 0,
                           std::size_t alignment = 64,
                           AllocationStrategy strategy = CacheAligned );

    ~QgsMemoryPool();

    /**
     * Allocates memory from the pool.
     * \param size Size in bytes to allocate
     * \param alignment Alignment requirement (0 = use pool default)
     * \return Pointer to allocated memory, or nullptr if allocation failed
     */
    void *allocate( std::size_t size, std::size_t alignment = 0 );

    /**
     * Deallocates memory back to the pool.
     * \param ptr Pointer to deallocate
     * \param size Original allocation size (for validation)
     */
    void deallocate( void *ptr, std::size_t size );

    /**
     * Allocates aligned memory for SIMD operations.
     * \param size Size in bytes
     * \param alignment Alignment boundary (must be power of 2)
     * \return Aligned memory pointer
     */
    void *allocateAligned( std::size_t size, std::size_t alignment = 32 );

    /**
     * Deallocates aligned memory.
     * \param ptr Memory pointer to free
     */
    void deallocateAligned( void *ptr );

    /**
     * Pre-allocates memory for frequently used sizes.
     * \param sizes Vector of commonly used allocation sizes
     * \return TRUE if pre-allocation succeeded
     */
    bool preallocate( const QVector<std::size_t> &sizes );

    /**
     * Returns statistics about pool usage.
     * \param totalAllocated Total bytes allocated
     * \param totalUsed Currently used bytes
     * \param fragmentation Fragmentation ratio (0.0-1.0)
     */
    void getStats( std::size_t &totalAllocated, std::size_t &totalUsed, double &fragmentation );

    /**
     * Defragments the memory pool to reduce fragmentation.
     * This may invalidate existing pointers.
     * \return TRUE if defragmentation was performed
     */
    bool defragment();

    /**
     * Clears the pool, deallocating all memory back to system.
     */
    void clear();

    /**
     * Reserves additional memory in the pool.
     * \param additionalSize Additional size to reserve in bytes
     * \return TRUE if reservation succeeded
     */
    bool reserve( std::size_t additionalSize );

    /**
     * Returns the allocation strategy.
     */
    AllocationStrategy strategy() const { return mStrategy; }

    /**
     * Sets the allocation strategy.
     * \param strategy New allocation strategy
     */
    void setStrategy( AllocationStrategy strategy ) { mStrategy = strategy; }

  private:
    // Memory block structure
    struct MemoryBlock
    {
      void *ptr;              //!< Pointer to memory
      std::size_t size;       //!< Block size
      bool free;              //!< Whether block is free
      std::size_t alignment;  //!< Alignment requirement

      MemoryBlock( void *p = nullptr, std::size_t s = 0, bool f = true, std::size_t a = 0 )
        : ptr( p ), size( s ), free( f ), alignment( a ) {}
    };

    // Pool data
    std::size_t mInitialSize;
    std::size_t mMaxSize;
    std::size_t mDefaultAlignment;
    AllocationStrategy mStrategy;
    std::size_t mTotalAllocated;
    std::size_t mTotalUsed;

    // Memory tracking
    QVector<MemoryBlock> mBlocks;
    QMap<void *, std::size_t> mAllocationSizes; // For validation

    // Thread synchronization
    QMutex mMutex;

    // Pre-allocated size caches
    QMap<std::size_t, std::deque<void *>> mSizeCache;

    // Helper methods
    void *allocateFromSystem( std::size_t size, std::size_t alignment );
    void deallocateToSystem( void *ptr, std::size_t size );
    MemoryBlock *findFreeBlock( std::size_t size, std::size_t alignment );
    bool splitBlock( const MemoryBlock &block, std::size_t size );
    void mergeFreeBlocks();
    bool shouldUseHugePages( std::size_t size ) const;
};

/**
 * \brief Cache-aware data structures for GIS processing.
 *
 * This class provides cache-friendly data structures optimized for
 * spatial data processing, including SoA (Struct of Arrays) layouts
 * that minimize cache misses during vectorized operations.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsCacheAwareData
{
  public:
    /**
     * Data layout strategies.
     */
    enum DataLayout
    {
      ArrayOfStructs,     //!< Traditional AoS layout (cache-unfriendly)
      StructOfArrays,     //!< SoA layout (cache-friendly)
      Hybrid,             //!< Hybrid layout balancing access patterns
      Compressed,         //!< Compressed layout for large datasets
    };

    /**
     * Creates cache-aware coordinate storage.
     * \param capacity Initial capacity for coordinate storage
     * \param layout Data layout strategy
     */
    explicit QgsCacheAwareData( std::size_t capacity = 1000000,
                               DataLayout layout = StructOfArrays );

    ~QgsCacheAwareData();

    /**
     * Adds coordinate data in batches.
     * \param xCoords X coordinates array
     * \param yCoords Y coordinates array
     * \param zCoords Z coordinates array (optional)
     * \param count Number of coordinates to add
     * \return TRUE if data was added successfully
     */
    bool addCoordinates( const double *xCoords, const double *yCoords,
                        const double *zCoords = nullptr, std::size_t count = 1 );

    /**
     * Retrieves coordinate data efficiently.
     * \param startIndex Starting index
     * \param count Number of coordinates to retrieve
     * \param xCoords Output X coordinates
     * \param yCoords Output Y coordinates
     * \param zCoords Output Z coordinates (optional)
     */
    void getCoordinates( std::size_t startIndex, std::size_t count,
                        double *xCoords, double *yCoords, double *zCoords = nullptr );

    /**
     * Processes coordinate data using a provided function.
     * \param processor Function to process coordinate data
     * \param startIndex Starting index for processing
     * \param count Number of coordinates to process
     */
    template<typename Processor>
    void processCoordinates( Processor &&processor, std::size_t startIndex = 0,
                           std::size_t count = 0 );

    /**
     * Performs cache-efficient neighbor search.
     * \param queryPoint Query point coordinates
     * \param maxDistance Maximum search distance
     * \param results Output vector of neighbor indices and distances
     */
    void findNeighbors( const double *queryPoint, double maxDistance,
                       QVector<QPair<std::size_t, double>> &results );

    /**
     * Optimizes data layout for cache efficiency.
     */
    void optimizeLayout();

    /**
     * Returns memory usage statistics.
     * \param bytesUsed Bytes currently used
     * \param cacheEfficiency Estimated cache efficiency (0.0-1.0)
     */
    void getMemoryStats( std::size_t &bytesUsed, double &cacheEfficiency );

  private:
    DataLayout mLayout;
    std::size_t mCapacity;
    std::size_t mSize;

    // SoA layout data
    std::unique_ptr<double[]> mXCoords;
    std::unique_ptr<double[]> mYCoords;
    std::unique_ptr<double[]> mZCoords;

    // Spatial index for neighbor searches
    std::unique_ptr<void *> mSpatialIndex; // Opaque pointer to spatial index

    // Memory pool for allocations
    std::unique_ptr<QgsMemoryPool> mMemoryPool;

    // Helper methods
    void resizeStorage( std::size_t newCapacity );
    void buildSpatialIndex();
    double estimateCacheEfficiency() const;
};

/**
 * \brief NUMA-aware memory management for multi-core systems.
 *
 * This class provides NUMA (Non-Uniform Memory Access) aware memory
 * allocation that optimizes memory placement based on CPU core affinity.
 *
 * \ingroup core
 * \since QGIS 3.40
 */
class CORE_EXPORT QgsNumaMemory
{
  public:
    /**
     * Returns TRUE if NUMA is supported on this system.
     */
    static bool numaSupported();

    /**
     * Returns the number of NUMA nodes.
     */
    static int numaNodeCount();

    /**
     * Allocates memory on a specific NUMA node.
     * \param size Size in bytes
     * \param node NUMA node number (-1 = any node)
     * \param alignment Memory alignment
     * \return Allocated memory pointer or nullptr on failure
     */
    static void *allocateOnNode( std::size_t size, int node = -1, std::size_t alignment = 64 );

    /**
     * Deallocates NUMA-aware memory.
     * \param ptr Memory pointer to deallocate
     * \param size Allocation size
     */
    static void deallocateFromNode( void *ptr, std::size_t size );

    /**
     * Binds current thread to a specific NUMA node.
     * \param node NUMA node number
     * \return TRUE if binding succeeded
     */
    static bool bindToNode( int node );

    /**
     * Gets the recommended NUMA node for the current thread.
     */
    static int currentNode();

    /**
     * Migrates memory to a different NUMA node.
     * \param ptr Memory pointer
     * \param size Memory size
     * \param targetNode Target NUMA node
     * \return TRUE if migration succeeded
     */
    static bool migrateToNode( void *ptr, std::size_t size, int targetNode );

  private:
    // NUMA system information
    static int sNumaNodes;
    static bool sNumaSupported;

    // System calls for NUMA operations
    static void detectNumaSupport();
};

#endif // QGSMEMORYPOOL_H
