// MTE MK1_81
// Copyleft 2026 by The Mojon Twins

// Churrera-like engine for the ZX81, 16K.

#include "config.h"
#include "rooms.h"
#include "definitions.h"

// Assets
#include "assets.h"

// Engine
#include "ult81.h"
#include "zx81.h"
#if ROOM_W > 8
	#include "zx81_wide.h"
#endif
#ifdef ENABLE_CUSTOM_FLICK
	#include "custom_flick.h"
#endif
#include "custom.h"
#ifdef ACTIVATE_SCRIPTING
	#include "scripting.h"
#endif
#include "engine.h"
#include "screens.h"
#include "mainloop.h"
