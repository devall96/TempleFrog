#pragma once
namespace gbarecomp { struct ExtendedViewFrameInfo; }
// First look at a wide view of the levels (TEMPLEFROG_WS_EXPERIMENT=1 only).
void templefrog_level_view_init(unsigned extra_left, unsigned extra_right);
void templefrog_level_view_frame(const gbarecomp::ExtendedViewFrameInfo* frame);
