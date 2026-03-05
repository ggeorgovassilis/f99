#include "3d/engine3d.h"
#include "debug/debug.h"
#include "graphics/graphics.h"
#include "input/input.h"
#include "scene/scene.h"
#include <stdio.h>
#include <stdlib.h>
#include <io.h>
#include "graphics/ega.h"
#include <string.h>
#include "horizon/horizon.h"
#include "misc/commandline.h"
#include "simulation/flightmodel.h"
#include "3d/dirtyregions.h"

// Movement speed in fixed-point (12.4 units)
#define MOVE_SPEED (FIXED_ONE)
// Turn speed in BRADS (16-bit angle increment)
#define TURN_SPEED (ANGLE_TURN >> 6)

// Visual-only camera pitch tweak: the Observer looks slightly down relative to
// the airplane pitch. This affects rendering only (not flight physics).
static const angle_t OBSERVER_PITCH_DOWN_OFFSET = DEG_TO_ANGLE(10);

static inline angle_t computeObserverPitch(angle_t airplanePitch) {
    return (angle_t)(airplanePitch - OBSERVER_PITCH_DOWN_OFFSET);
}

static void redirectStderrToStdout() {
    // Make stderr share the same underlying handle as stdout.
    // This helps environments that capture stdout but not stderr.
    fflush(stdout);
    fflush(stderr);
    dup2(fileno(stdout), fileno(stderr));
    setvbuf(stderr, 0, _IONBF, 0);
}

struct StartState {
    Vector3L position;
    angle_t yaw;
    angle_t pitch;
    angle_t roll;
};

class F99 {
  public:
    F99(SceneBuilder::SceneId sceneId, bool waitForVBlank, bool isStationary,
        const StartState &startState, ushort cockpitHeightPx)
        : ega(), gfx(ega), input(), engine(0), scene(SCENE_MAX_OBJECTS),
          observer(), flightModel(), isStationary(isStationary) {

        pageStates[0].initialized = false;
        pageStates[1].initialized = false;

        logf("Starting F99...");

        ega.setWaitForVBlank(waitForVBlank);
        ega.init();
        logf("Graphics initialized.");

        engine = new Engine3D(gfx.getWidth(), gfx.getHeight(), cockpitHeightPx);

        for (int i = 0; i < 4; ++i) {
            dirtyRegions[i].setScreenSize(gfx.getWidth(), gfx.getHeight());
            dirtyRegions[i].clear();
        }

        // vFOV = 60 degrees (hardcoded in Engine3D), near = 1, far = 2000
        // Aspect is derived from the active graphics mode.
        int viewH = (int)engine->getWorldViewHeightPx();
        fixed12_4_t aspect =
            fixedDiv(INT_TO_FIXED(viewH), INT_TO_FIXED((int)gfx.getWidth()));
        fixed12_4_t nearPlane = FIXED_ONE; // 1.0 (Unit: 16)
        // Increased draw distance to accommodate large landmarks (mountains).
        // Max safe range for Q12.4 (16-bit) is ~2000 units.
        fixed12_4_t farPlane = INT_TO_FIXED(2000);
        engine->setProjection(aspect, nearPlane, farPlane);
        logf("Engine initialized.");

        SceneBuilder::buildScene(sceneId, scene);

        logf("Scene built.");

        flightModel.setPosition(startState.position);
        flightModel.setOrientation(startState.yaw, startState.pitch,
                                   startState.roll);

        // Sync init state
        observer.setPosition(flightModel.getPosition());
        observer.setYaw(flightModel.getYaw());
        observer.setPitch(computeObserverPitch(flightModel.getPitch()));
        observer.setRoll(flightModel.getRoll());
    }

    ~F99() { cleanup(); }

    int run() { return gameLoop(); }

  private:
    EGA ega;
    RenderGfx gfx;
    Input input;
    Engine3D *engine;
    Scene scene;
    Observer observer;
    FlightModel flightModel;
    bool isStationary;
    DirtyRegions dirtyRegions[4];
    struct PageState {
        bool initialized;
        angle_t pitch, roll;
    } pageStates[2];

    void cleanup() {
        scene.destroy();
        delete engine;
        engine = 0;
        ega.close();
        closeDebugLog();
    }

    int gameLoop() {
        bool running = true;
        int frameCount = 0;
        logf("Entering main loop.");
        int initialCount =
            0; // We can't access private static directly, relying on log output
               // or we can add a getter. But wait, logStatistics prints it.

        while (running) {
            running = input.handleInput(flightModel, TURN_SPEED);
            if (!running)
                break;

            if (!isStationary) {
                flightModel.update();
            }

            // Sync observer with physics
            observer.setPosition(flightModel.getPosition());
            observer.setYaw(flightModel.getYaw());
            observer.setPitch(computeObserverPitch(flightModel.getPitch()));
            observer.setRoll(flightModel.getRoll());

            // Determine dirty region index for the current frame
            // Page 0: frames 1, 3, 5... (if starting on page 1)
            // Page 1: frames 0, 2, 4...
            // Logic:
            // Frame 0 (Page 1): use dirty[2] or [3]. Let's say [3].
            // Frame 1 (Page 0): use dirty[0] or [1]. Let's say [1].
            // Frame 2 (Page 1): use dirty[2].
            // Frame 3 (Page 0): use dirty[0].

            // Map:
            // Frame % 4 == 0 -> Page 1, Curr=3 (Prev=2)
            // Frame % 4 == 1 -> Page 0, Curr=1 (Prev=0)
            // Frame % 4 == 2 -> Page 1, Curr=2 (Prev=3)
            // Frame % 4 == 3 -> Page 0, Curr=0 (Prev=1)

            // Simplified:
            // Page base index: ((frameCount % 2) == 0) ? 2 : 0;
            // Within page, swap every time we visit.
            // slot = (frameCount / 2) % 2;
            // index = base + slot; -> But we want current to rotate.
            // Let's us explicit map:
            int dirtyIdx = 0;
            switch (frameCount & 3) {
            case 0:
                dirtyIdx = 3;
                break;
            case 1:
                dirtyIdx = 1;
                break;
            case 2:
                dirtyIdx = 2;
                break;
            case 3:
                dirtyIdx = 0;
                break;
            }

            // dirtyRegions indices are grouped by physical EGA page:
            // - Page 0 uses slots 0 and 1
            // - Page 1 uses slots 2 and 3
            // So convert dirtyIdx -> pageIdx via /2.
            int pageIdx = (dirtyIdx >> 1); // 0 or 1
            bool fullClear = false;

            if (!pageStates[pageIdx].initialized) {
                fullClear = true;
                pageStates[pageIdx].initialized = true;
            } else if (pageStates[pageIdx].pitch != observer.getPitch() ||
                       pageStates[pageIdx].roll != observer.getRoll()) {
                fullClear = true;
            }

            // Update state
            pageStates[pageIdx].pitch = observer.getPitch();
            pageStates[pageIdx].roll = observer.getRoll();

            dirtyRegions[dirtyIdx].clear();

            engine->renderScene(scene, observer, gfx, dirtyRegions[dirtyIdx],
                                dirtyRegions[dirtyIdx ^ 1],
                                flightModel.getSpeed(), fullClear);

            logFps();

            frameCount++;
        }

        return 0;
    }
};

int main(int argc, char **argv) {
    redirectStderrToStdout();

    CommandLineArgs args(argc, argv);
    const bool waitForVBlank = args.hasFlag("/vblank");
    const bool isStationary = args.hasFlag("/static");

    StartState startState;
    if (args.hasFlag("/demo")) {
        // Demo mode: start near the city clusters, facing back toward them.
        startState.position = Vector3(500, 30, 220);
        startState.yaw = ANGLE_180;
        startState.pitch = 0;
        startState.roll = 2000;
    } else {
        startState.position = Vector3(0, 43, 0);
        startState.yaw = DEG_TO_ANGLE(28);
        startState.pitch = 0;
        startState.roll = 0;
    }

    F99 app(SceneBuilder::SCENE_PRIMARY, waitForVBlank, isStationary,
            startState, 70);
    return app.run();
}