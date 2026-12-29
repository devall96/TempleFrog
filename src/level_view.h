#pragma once
#include "runtime.h"

// Widescreen for the levels (Display > Widescreen, off by default). Hooks for
// gbarecomp::RunOptions; the game itself runs the same with or without it.
constexpr int kTempleFrogMaxViewWidth = 480;
void templefrog_level_view_init(unsigned extra_left, unsigned extra_right);
void templefrog_level_view_frame(const gbarecomp::ExtendedViewFrameInfo* frame);
void templefrog_level_view_request(gbarecomp::RunOptions::PresentationRequest* request);
void templefrog_level_view_geometry(gbarecomp::ViewGeometry* geometry, int drawable_width, int drawable_height);
