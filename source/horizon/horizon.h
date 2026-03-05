#ifndef HORIZON
#define HORIZON

#include "../graphics/ega.h"

#include "../graphics/graphics.h"
#include "../3d/observer.h"
#include "../misc/rectangle.h"
#include "../misc/dda_stepper.h"

#define SKY EGA_LIGHT_BLUE
#define GROUND EGA_GREEN

class Horizon {
	public:
		Horizon(short focalPx = 0);

		// Sets perspective focal length in pixels and caches focal^2.
		void setFocalLength(short focalPx);

		// Prepares per-frame horizon parameters based on the Observer's view.
		// Call once per frame before drawing one or more windows.
		void prepare(const Observer &observer, ushort screenW, ushort screenH);

		// Draws sky/ground fill for a window using the prepared parameters.
		// The window is expected to snap to 8-pixel boundaries for efficiency (EGA byte-aligned).
		void draw(RenderGfx &gfx, const Rectangle &window);

	private:
		enum HorizonCase {
			CASE_HORIZONTAL,
			CASE_VERTICAL,
			CASE_GENERAL
		};

		ushort screenW;
		ushort screenH;
		ushort halfW;
		ushort halfH;
		short focal;
		long focalSquared;

		fixed28_4_t lineAx;
		fixed28_4_t lineBy;
		fixed28_4_t lineCcFull;
		long generalSlopeNum;
		long generalSlopeDen;
		fixed16_16_t generalStepFP;
		uchar generalLeftColor;
		uchar generalRightColor;
		HorizonCase horizonCase;
		bool lineValid;
};

#endif