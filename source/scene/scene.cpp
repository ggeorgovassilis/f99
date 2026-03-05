#include "scene.h"
#include "../3d/cuboid.h"
#include "../3d/groundsurface.h"
#include "../3d/mountain3d.h"
#include "../debug/debug.h"
#include "../3d/math3d.h"
#include "stdio.h"
#include <math.h>
#include "../graphics/ega.h"
#include "../3d/fixedarithmetics.h"
#include <new>
#include <assert.h>
#include "../misc/vscodequirks.h"

#define COLOR_CYAN EGA_CYAN
#define COLOR_RED EGA_RED
#define COLOR_WHITE EGA_WHITE
#define COLOR_BLACK EGA_BLACK
#define COLOR_GRAY EGA_DARK_GRAY
#define COLOR_LIGHT_GRAY EGA_LIGHT_GRAY
#define COLOR_YELLOW EGA_YELLOW
#define COLOR_BROWN EGA_BROWN
#define COLOR_LIGHT_CYAN EGA_LIGHT_CYAN
#define COLOR_LIGHT_GREEN EGA_LIGHT_GREEN

// Forward declarations

static void sanitize(Object3D &obj) {
    if (obj.visibilityDistance == 0) {
        fixed12_4_t radius = obj.getBoundingRadius();
        if (radius <= 0) {
            radius = INT_TO_FIXED(1);
        }
        const long vis = (long)radius * 2L;
        logf("Sanitize: setting visibilityDistance to %d for object with "
             "radius %d\n",
             FIXED_TO_INT(clampFixed12_4(vis)), FIXED_TO_INT(radius));
        obj.visibilityDistance = clampFixed12_4(vis);
    }
}

Scene::Scene(int maxObjects)
    : ownedObjects(0), numOwnedObjects(0), backgroundObjects(0),
      numBackgroundObjects(0), genericObjects(0), numGenericObjects(0),
      maxObjects(maxObjects) {
    ASSERT(maxObjects > 0, "Scene maxObjects must be > 0");
    ownedObjects = new Object3D *[maxObjects];
    backgroundObjects = new Object3D *[maxObjects];
    genericObjects = new Object3D *[maxObjects];
    ASSERT(ownedObjects != NULL, "Failed to allocate scene ownedObjects");
    ASSERT(backgroundObjects != NULL,
           "Failed to allocate scene backgroundObjects");
    ASSERT(genericObjects != NULL, "Failed to allocate scene genericObjects");
}

Cuboid *Scene::createCuboid(ushort width, ushort height, ushort depth,
                            uchar colorFront, uchar colorSide, uchar colorTop) {

    ASSERT(numOwnedObjects < maxObjects, "Scene ownedObjects full");

    Cuboid *cuboid =
        new Cuboid(width, height, depth, colorFront, colorSide, colorTop);

    ownedObjects[numOwnedObjects++] = cuboid;
    addObject(cuboid);
    cuboid->visibilityDistance = INT_TO_FIXED(200);
    return cuboid;
}

GroundSurface *Scene::createGroundSurface(ushort width, ushort depth,
                                          uchar color) {
    ASSERT(numOwnedObjects < maxObjects, "Scene ownedObjects full");

    GroundSurface *ground = new GroundSurface(width, depth, color);
    ownedObjects[numOwnedObjects++] = ground;
    addBackgroundObject(ground);
    return ground;
}

GroundSurface *Scene::createGroundSurfaceAt(const Vector3L &center,
                                            ushort width, ushort depth,
                                            uchar color) {
    GroundSurface *ground = createGroundSurface(width, depth, color);
    ground->position = center;
    return ground;
}

Mountain3D *Scene::createMountain(ushort baseSize, ushort height,
                                  uchar colorSide0, uchar colorSide1,
                                  uchar colorSide2) {
    ASSERT(numOwnedObjects < maxObjects, "Scene ownedObjects full");

    Mountain3D *m =
        new Mountain3D(baseSize, height, colorSide0, colorSide1, colorSide2);
    m->setType(OBJ_LANDMARK | OBJ_RADAR_VISIBLE | OBJ_FAR_VISIBLE);
    ownedObjects[numOwnedObjects++] = m;
    // Keep create* methods consistent: immediately register into the scene's
    // generic render list.
    addObject(m);
    return m;
}

void Scene::addObject(Object3D *obj) {
    ASSERT(obj != NULL, "Scene addObject: null object");
    ASSERT(genericObjects != NULL,
           "Scene addObject: genericObjects not allocated");
    ASSERT(backgroundObjects != NULL,
           "Scene addObject: backgroundObjects not allocated");

    // Prevent duplicates across both lists.
    for (int i = 0; i < numGenericObjects; ++i) {
        if (genericObjects[i] == obj) {
            sanitize(*obj);
            return;
        }
    }
    for (int i = 0; i < numBackgroundObjects; ++i) {
        if (backgroundObjects[i] == obj) {
            sanitize(*obj);
            return;
        }
    }

    ASSERT(numGenericObjects < maxObjects, "Scene genericObjects full");
    genericObjects[numGenericObjects++] = obj;
    sanitize(*obj);
}

void Scene::addBackgroundObject(Object3D *obj) {
    ASSERT(obj != NULL, "Scene addBackgroundObject: null object");
    ASSERT(backgroundObjects != NULL,
           "Scene addBackgroundObject: backgroundObjects not allocated");
    ASSERT(genericObjects != NULL,
           "Scene addBackgroundObject: genericObjects not allocated");

    // Prevent duplicates across both lists.
    for (int i = 0; i < numBackgroundObjects; ++i) {
        if (backgroundObjects[i] == obj) {
            sanitize(*obj);
            return;
        }
    }
    for (int i = 0; i < numGenericObjects; ++i) {
        assert(genericObjects[i] != obj);
    }

    ASSERT(numBackgroundObjects < maxObjects, "Scene backgroundObjects full");
    backgroundObjects[numBackgroundObjects++] = obj;
    sanitize(*obj);
}

// Creates a rectangular prism with per-side colors (front/right/top).
static Cuboid *createBuilding(Scene &scene, const Vector3L &pos,
                              ushort halfWidth, ushort halfHeight,
                              ushort halfDepth, uchar colorFront,
                              uchar colorSide, uchar colorTop, uchar flags) {
    // 2 * half dimensions for full W/H/D
    Cuboid *obj =
        scene.createCuboid(halfWidth * 2, halfHeight * 2, halfDepth * 2,
                           colorFront, colorSide, colorTop);

    obj->position = pos;
    obj->setType(flags);

    // Note: Scene::createCuboid() sets visibilityDistance explicitly.

    return obj;
}

// Simple LCG for deterministic procedural generation
static unsigned long g_procSeed = 11223344;
static int procRand(int min, int max) {
    g_procSeed = g_procSeed * 1103515245 + 12345;
    int r = (int)((g_procSeed >> 16) & 0x7FFF);
    return min + (r % (max - min + 1));
}

static inline unsigned long sq_u32(int v) {
    const long lv = (long)v;
    return (unsigned long)(lv * lv);
}

static bool isFarFromFixedPoints(int x, int z, const Vector3L *centers,
                                 int numCenters, int minDist) {
    const unsigned long minDistSq = sq_u32(minDist);
    for (int i = 0; i < numCenters; ++i) {
        const int cx = fixed28_4_to_int(centers[i].x);
        const int cz = fixed28_4_to_int(centers[i].z);
        const int dx = x - cx;
        const int dz = z - cz;
        const unsigned long d2 = sq_u32(dx) + sq_u32(dz);
        if (d2 < minDistSq) {
            return false;
        }
    }
    return true;
}

// Procedurally generates a cluster of buildings
static void createCityCluster(Scene &scene, const Vector3L &center,
                              int numBuildings, int spreadRadius) {
    // Add a ground patch under the cluster. This is rendered as background
    // geometry (handled by Engine3D) so it won't overdraw buildings.
    const int pad = 20;
    const ushort size = (ushort)((spreadRadius + pad) * 2);

    fixed28_4_t centerY;
    centerY = center.y;
    centerY -= INT_TO_FIXED28_4(2);
    Vector3L foundationCenter = Vector3L(center.x, centerY, center.z);
    // Keep tiles modest to reduce near-plane/pitch artifacts for very large
    // quads.
    for (int i = 0; i < numBuildings; ++i) {
        int w = procRand(2, 4);
        int d = procRand(2, 3);
        int h = procRand(5, 10);

        int offX = procRand(-spreadRadius, spreadRadius);
        int offZ = procRand(-spreadRadius, spreadRadius);

        Vector3L pos = center;
        pos.x += INT_TO_FIXED28_4(offX);
        pos.z += INT_TO_FIXED28_4(offZ);
        // Adjust Y so building sits on the ground plane defined by center.y
        // Building center Y = ground Y + halfHeight
        pos.y += INT_TO_FIXED28_4(h / 2);

        // Building Styles
        uchar cFront, cSide, cTop;
        int style = procRand(0, 2);

        if (style == 0) { // "Corporate Glass" - Cyan/Blue
            cFront = COLOR_CYAN;
            cSide = COLOR_LIGHT_CYAN;
            cTop = COLOR_BLACK;
        } else if (style == 1) { // "Brick" - Red/Brown
            cFront = COLOR_RED;
            cSide = COLOR_BROWN;
            cTop = COLOR_GRAY; // Dark roof
        } else {               // "Concrete" - Grays
            cFront = COLOR_GRAY;
            cSide = COLOR_LIGHT_GRAY;
            cTop = COLOR_WHITE;
        }
        // we only need one building per city cluster to show on the radar
        uchar flags = (uchar)(OBJ_LANDMARK | (i == 0 ? OBJ_RADAR_VISIBLE : 0));
        createBuilding(scene, pos, (ushort)w, (ushort)(h / 2), (ushort)d,
                       cFront, cSide, cTop, flags);
    }
}

static void createFarm(Scene &scene, const Vector3L &groundCenter,
                       uchar fieldColor, uchar flags) {
    // Small colored patch plus a single building ("barn").
    GroundSurface *ground =
        scene.createGroundSurfaceAt(groundCenter, 20, 20, fieldColor);
    ground->visibilityDistance = INT_TO_FIXED(800);
    Vector3L buildingPos = groundCenter;
    buildingPos.y += INT_TO_FIXED28_4(1);
    buildingPos.z += INT_TO_FIXED28_4(5);

    Cuboid *barn = createBuilding(scene, buildingPos, 2, 2, 1, COLOR_BROWN,
                                  COLOR_RED, COLOR_CYAN, flags);

    barn->visibilityDistance = INT_TO_FIXED(30);
}

static void createFarmsAroundMap(Scene &scene, int numFarms, int worldHalfSize,
                                 int minSpacing, const Vector3L *avoidCenters,
                                 int numAvoidCenters, int avoidRadius) {
    // Place farms in world coordinates (integer units). Deterministic.
    // We avoid clustering, and we avoid known city centers.
    int placedX[64];
    int placedZ[64];
    int placed = 0;

    const int maxPlace = (numFarms > 64) ? 64 : numFarms;
    const int maxAttempts = maxPlace * 60;

    for (int attempt = 0; attempt < maxAttempts && placed < maxPlace;
         ++attempt) {
        const int x = procRand(-worldHalfSize, worldHalfSize);
        const int z = procRand(-worldHalfSize, worldHalfSize);

        // Keep some breathing room around the origin (player start / general
        // clutter).
        if (iabs_short((short)x) + iabs_short((short)z) < 140) {
            continue;
        }

        if (!isFarFromFixedPoints(x, z, avoidCenters, numAvoidCenters,
                                  avoidRadius)) {
            continue;
        }

        bool farFromOtherFarms = true;
        for (int i = 0; i < placed; ++i) {
            const int dx = x - placedX[i];
            const int dz = z - placedZ[i];
            const unsigned long d2 = sq_u32(dx) + sq_u32(dz);
            if (d2 < sq_u32(minSpacing)) {
                farFromOtherFarms = false;
                break;
            }
        }
        if (!farFromOtherFarms) {
            continue;
        }

        // Field color variety.
        uchar fieldColor;
        switch (procRand(0, 2)) {
        case 0:
            fieldColor = COLOR_YELLOW;
            break;
        case 1:
            fieldColor = COLOR_LIGHT_GREEN;
            break;
        case 2:
            fieldColor = COLOR_BROWN;
            break;
        }

        // Don't spam radar: only some farms are radar-visible.
        uchar flags = (uchar)OBJ_LANDMARK;

        createFarm(scene, Vector3L(x, -1, z), fieldColor, flags);
        placedX[placed] = x;
        placedZ[placed] = z;
        placed++;
    }
}

void Scene::destroy() {
    if (ownedObjects) {
        for (int i = 0; i < numOwnedObjects; ++i) {
            Object3D *obj = ownedObjects[i];
            if (obj) {
                delete obj;
            }
        }
        delete[] ownedObjects;
        ownedObjects = 0;
        numOwnedObjects = 0;
    }

    if (backgroundObjects) {
        delete[] backgroundObjects;
        backgroundObjects = 0;
    }
    if (genericObjects) {
        delete[] genericObjects;
        genericObjects = 0;
    }
    numBackgroundObjects = 0;
    numGenericObjects = 0;
    maxObjects = 0;
}

Scene::~Scene() { destroy(); }

void SceneBuilder::createMountains(Scene &scene) {
    // Add a few mountains as large, distant landmarks.
    Mountain3D *m0 = scene.createMountain(520, 90, COLOR_GRAY, COLOR_LIGHT_GRAY,
                                          COLOR_WHITE);
    m0->position = Vector3L(900, -1, 1400);
    m0->addType(OBJ_LANDMARK);
    scene.addObject(m0);

    Mountain3D *m1 = scene.createMountain(460, 120, COLOR_BROWN, COLOR_GRAY,
                                          COLOR_LIGHT_GRAY);
    m1->position = Vector3L(-1100, -1, 1700);
    m1->addType(OBJ_LANDMARK);
    scene.addObject(m1);
    Mountain3D *m2 = scene.createMountain(340, 110, COLOR_GRAY, COLOR_BROWN,
                                          COLOR_LIGHT_GRAY);
    m2->position = Vector3L(1400, -1, -900);
    m2->addType(OBJ_LANDMARK);
    scene.addObject(m2);
}

void SceneBuilder::buildScene(SceneId /*id*/, Scene &scene) {
    logf("Building scene...");

    const Vector3L cityCenters[4] = {
        Vector3L(0, -1, 100), Vector3L(-3550, -1, 150), Vector3L(3300, -1, 300),
        Vector3L(200, -1, 500)};

    // Create a few city clusters
    createCityCluster(scene, cityCenters[0], 7, 30);
    createCityCluster(scene, cityCenters[1], 5, 40);

    createCityCluster(scene, cityCenters[2], 10, 30);
    createCityCluster(scene, cityCenters[3], 5, 40);

    // Procedurally scatter more farms around the map.
    createFarmsAroundMap(scene, 20, 2000, 110, cityCenters, 4, 140);

    createMountains(scene);

    logf("Scene built.");
}
