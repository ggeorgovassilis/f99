#ifndef STATCOUNTERS_H
#define STATCOUNTERS_H

#include "../misc/f99types.h"

// Global performance/stat counters.
//
// Note: Keep this lightweight and 8086-friendly.
// - No dynamic allocation.
// - Plain integral counters.

class StatCounters {
  public:
    enum CounterId {
        CULL_DIST = 0,
        CULL_DOT,
        COUNTER_COUNT
    };

    StatCounters();

    /**
     * Resets all counters to zero.
     */
    void resetAll();

    void inc(CounterId id);
    void add(CounterId id, unsigned int delta);

    unsigned int get(CounterId id) const;

    // Formats the current counters into a human-readable string.
    // The result is always NUL-terminated as long as outSize > 0.
    void cullStats(char *out, unsigned int outSize) const;
    void spatialGridStats(char *out, unsigned int outSize) const;
    
    // Convenience helpers (kept explicit for readability at call sites).
    void incCullDist();
    void incCullDot();

    unsigned int getCullDist() const;
    unsigned int getCullDot() const;

    /**
     * Records SpatialGrid2D build-time stats (planar XZ grid).
     * Call once after building/rebuilding the index.
     */
    void setSpatialGridBuildStats(unsigned int numCells,
                                 unsigned int numNonEmptyCells,
                                 unsigned int maxCellOccupancy,
                                 unsigned int numObjectsIndexed);

    /**
     * Records a single SpatialGrid2D query's work/return counts.
     */
    void addSpatialGridQuery(unsigned int cellsVisited,
                             unsigned int candidatesConsidered,
                             unsigned int resultsReturned);

  private:
    unsigned int m_values[COUNTER_COUNT];

};

// Global stats instance
extern StatCounters g_stats;

#endif
