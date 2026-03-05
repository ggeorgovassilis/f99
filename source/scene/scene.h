#ifndef SCENE_H
#define SCENE_H

#include "../3d/object3d.h"
#include "../3d/fixedarithmetics.h"
#include "../3d/cuboid.h"

class GroundSurface;
class Mountain3D;

#define SCENE_MAX_OBJECTS 200

class Scene {
  public:
    explicit Scene(int maxObjects);
    ~Scene();

  private:
    // Non-copyable: Scene owns raw pointers. Returning/copying by value would
    // shallow-copy ownership and double-free.
    Scene(const Scene &);
    Scene &operator=(const Scene &);

  public:
    // Object3D* getObjects() { return objects; } -- Deprecated/Removed
    // const Object3D* getObjects() const { return objects; } -- Deprecated/Removed
    // Use getObject(i) instead.

    // Creates a Cuboid object owned by the scene and registers it in the
    // generic render list.
    Cuboid* createCuboid(ushort width, ushort height, ushort depth, 
                         uchar colorFront, uchar colorSide, uchar colorTop);

    // Creates a single-color flat ground surface (XZ plane patch) owned by the
    // scene and registers it in the background render list.
    GroundSurface* createGroundSurface(ushort width, ushort depth, uchar color);

    // Creates a trihedral mountain (tetrahedral sides only) with per-face
    // colors owned by the scene and registers it in the generic render list.
    Mountain3D* createMountain(ushort baseSize, ushort height,
                  uchar colorSide0, uchar colorSide1,
                  uchar colorSide2);

    // Creates and positions a single-color flat ground surface.
    // The surface is centered at the given world position.
    GroundSurface* createGroundSurfaceAt(const Vector3L &center,
                       ushort width,
                       ushort depth,
                       uchar color);

    // Adds an object to the scene's generic render list.
    // Safe to call for objects created via the scene allocation helpers;
    // duplicates are ignored and the object is sanitized.
    void addObject(Object3D *obj); // Generic objects (non-background)

    // Adds an object to the background list (e.g. ground patches).
    // Duplicates are ignored and the object is sanitized.
    void addBackgroundObject(Object3D *obj);

    // Releases all object geometry and the object array.
    // Safe to call multiple times.
    void destroy();

    // Generic objects (legacy API).
    int getNumObjects() const { return numGenericObjects; }
    Object3D* getObject(int index) { return genericObjects[index]; }
    const Object3D* getObject(int index) const { return genericObjects[index]; }

    // Explicit accessors.
    int getNumGenericObjects() const { return numGenericObjects; }
    Object3D* getGenericObject(int index) { return genericObjects[index]; }
    const Object3D* getGenericObject(int index) const { return genericObjects[index]; }

    int getNumBackgroundObjects() const { return numBackgroundObjects; }
    Object3D* getBackgroundObject(int index) { return backgroundObjects[index]; }
    const Object3D* getBackgroundObject(int index) const { return backgroundObjects[index]; }

  private:
    // Tracks objects owned by the scene for memory management
    Object3D **ownedObjects;
    int numOwnedObjects;

    // Background objects (e.g. GroundSurface). Rendered in a separate pass.
    Object3D **backgroundObjects;
    int numBackgroundObjects;

    // Generic objects (everything else).
    Object3D **genericObjects;
    int numGenericObjects;

    int maxObjects;
};

class SceneBuilder {
  public:
  enum SceneId {
    SCENE_PRIMARY = 0,
    SCENE_SECONDARY = 1
  };

  // Populates an already-constructed scene.
  static void buildScene(SceneId id, Scene &scene);

  private:
    static void createMountains(Scene &scene);
};

#endif
