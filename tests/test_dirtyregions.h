#ifndef TEST_DIRTYREGIONS_H
#define TEST_DIRTYREGIONS_H

#include "test_framework.h"
#include "../source/3d/dirtyregions.h"

static void test_dirtyregions_snaps_and_normalizes() {
    printf("Test: DirtyRegions Snap/Normalize... ");

    DirtyRegions d(320, 200);
    d.clear();

    // Non-aligned X. Original inclusive range [3..10] => width 8.
    // Y range [5..7] => height 3.
    d.add(3, 5, 8, 3);

    TEST_ASSERT_EQUAL(1, d.getCount());
    const Rectangle *r = d.getRegions();

    TEST_ASSERT(r[0].width > 0);
    TEST_ASSERT(r[0].height > 0);

    // Original X range [3..10] should expand to byte boundaries: [0..16).
    TEST_ASSERT_EQUAL(0, r[0].x);
    TEST_ASSERT_EQUAL(16, r[0].width);

    // Y should remain [5..8) => height 3.
    TEST_ASSERT_EQUAL(5, r[0].y);
    TEST_ASSERT_EQUAL(3, r[0].height);

    // Alignment invariants.
    TEST_ASSERT_EQUAL(0, (int)(r[0].x & 7));
    TEST_ASSERT_EQUAL(0, (int)(r[0].width & 7));
    TEST_ASSERT_EQUAL(7, (int)(((ushort)(r[0].x + r[0].width - 1)) & 7));

    printf("Done\n");
}

static void test_dirtyregions_coalesces_touching() {
    printf("Test: DirtyRegions Coalesce Touching... ");

    DirtyRegions d(320, 200);
    d.clear();

    // Two adjacent rectangles that touch at the edge after snapping.
    // First covers [0..7] at y=10, second covers [8..15] at y=10.
    d.add(0, 10, 8, 1);
    d.add(8, 10, 8, 1);

    TEST_ASSERT_EQUAL(1, d.getCount());
    const Rectangle *r = d.getRegions();

    TEST_ASSERT_EQUAL(0, r[0].x);
    TEST_ASSERT_EQUAL(16, r[0].width);
    TEST_ASSERT_EQUAL(10, r[0].y);
    TEST_ASSERT_EQUAL(1, r[0].height);

    printf("Done\n");
}

static void test_dirtyregions_overflow_merges_into_first() {
    printf("Test: DirtyRegions Overflow Merge... ");

    // Use a synthetic screen height so this test still holds when
    // MAX_REGIONS increases. The test generates rectangles at y=i*2 and one
    // extra at y=MAX_REGIONS*2.
    const ushort screenW = 320;
    const ushort screenH = (ushort)(DirtyRegions::MAX_REGIONS * 2 + 2);
    DirtyRegions d(screenW, screenH);
    d.clear();

    // Add MAX_REGIONS non-overlapping rectangles. Ensure they do not touch by
    // spacing Y by 2 (touching is considered overlap due to +1 rule).
    for (int i = 0; i < DirtyRegions::MAX_REGIONS; ++i) {
        const ushort y = (ushort)(i * 2);
        d.add(0, y, 8, 1);
    }

    TEST_ASSERT_EQUAL(DirtyRegions::MAX_REGIONS, d.getCount());

    // Adding one more should not increase count; it should merge into regions[0].
    d.add(0, (ushort)(DirtyRegions::MAX_REGIONS * 2), 8, 1);

    TEST_ASSERT_EQUAL(DirtyRegions::MAX_REGIONS, d.getCount());

    const Rectangle *r = d.getRegions();
    TEST_ASSERT_EQUAL(0, r[0].x);
    TEST_ASSERT_EQUAL(8, r[0].width);
    TEST_ASSERT_EQUAL(0, r[0].y);
    TEST_ASSERT_EQUAL((ushort)(DirtyRegions::MAX_REGIONS * 2 + 1), r[0].height);

    printf("Done\n");
}

static void test_dirtyregions_containment_keeps_bounds() {
    printf("Test: DirtyRegions Containment... ");

    DirtyRegions d(320, 200);
    d.clear();

    // Large rect, then a small rect fully inside it.
    d.add(9, 10, 10, 5);
    d.add(12, 12, 2, 2);

    TEST_ASSERT_EQUAL(1, d.getCount());
    const Rectangle *r = d.getRegions();

    // First rect snaps X to 8 and width to 16 (covers [8..24)).
    TEST_ASSERT_EQUAL(8, r[0].x);
    TEST_ASSERT_EQUAL(10, r[0].y);
    TEST_ASSERT_EQUAL(16, r[0].width);
    TEST_ASSERT_EQUAL(5, r[0].height);

    printf("Done\n");
}

static void test_dirtyregions_coalesces_vertical_touch() {
    printf("Test: DirtyRegions Coalesce Vertical Touch... ");

    DirtyRegions d(320, 200);
    d.clear();

    // Two rectangles stacked vertically that touch at an edge.
    d.add(1, 20, 7, 2);  // snaps to x=0, width=8, y=[20..22)
    d.add(1, 22, 7, 2);  // y=[22..24)

    TEST_ASSERT_EQUAL(1, d.getCount());
    const Rectangle *r = d.getRegions();

    TEST_ASSERT_EQUAL(0, r[0].x);
    TEST_ASSERT_EQUAL(20, r[0].y);
    TEST_ASSERT_EQUAL(8, r[0].width);
    TEST_ASSERT_EQUAL(4, r[0].height);

    printf("Done\n");
}

inline void run_dirtyregions_tests() {
    test_dirtyregions_snaps_and_normalizes();
    test_dirtyregions_coalesces_touching();
    test_dirtyregions_overflow_merges_into_first();
    test_dirtyregions_containment_keeps_bounds();
    test_dirtyregions_coalesces_vertical_touch();
}

#endif
