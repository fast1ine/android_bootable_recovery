// keynav.hpp - 5-way navigation keycode normalization for TWRP
// aistb2: front panel + IR remote routed by keycode (no event device name filter)

#ifndef _KEYNAV_HPP
#define _KEYNAV_HPP

enum KeyNavDirection {
	NAV_NONE = 0,
	NAV_UP,
	NAV_DOWN,
	NAV_LEFT,
	NAV_RIGHT,
	NAV_SELECT,
	NAV_BACK,
};

// Map raw Linux input keycode to navigation command.
// Returns NAV_NONE if key is not a navigation key.
KeyNavDirection MapKeyToNav(int key);

#endif // _KEYNAV_HPP
