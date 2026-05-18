// keynav.cpp - keycode -> NAV_* mapping (no event-device-name filtering).
// Front panel keys:  KEY_CHANNELUP/DOWN, KEY_VOLUMEUP/DOWN, KEY_POWER
// IR remote keys:    KEY_UP/DOWN/LEFT/RIGHT, KEY_REPLY (OK), KEY_BACK, KEY_POWER
// Generic fallback:  KEY_ENTER, KEY_OK, KEY_SELECT, KEY_CLEAR, KEY_ESC
// KEY_POWER is consumed as NAV_SELECT - never routed to blank/lock.

#include <linux/input.h>
#include "keynav.hpp"

KeyNavDirection MapKeyToNav(int key)
{
	switch (key) {
#ifdef KEY_CHANNELUP
		case KEY_CHANNELUP:
#endif
		case KEY_UP:
			return NAV_UP;

#ifdef KEY_CHANNELDOWN
		case KEY_CHANNELDOWN:
#endif
		case KEY_DOWN:
			return NAV_DOWN;

		case KEY_VOLUMEDOWN:
		case KEY_LEFT:
			return NAV_LEFT;

		case KEY_VOLUMEUP:
		case KEY_RIGHT:
			return NAV_RIGHT;

		case KEY_POWER:
		case KEY_ENTER:
#ifdef KEY_REPLY
		case KEY_REPLY:
#endif
#ifdef KEY_OK
		case KEY_OK:
#endif
#ifdef KEY_SELECT
		case KEY_SELECT:
#endif
			return NAV_SELECT;

		case KEY_BACK:
		case KEY_ESC:
#ifdef KEY_CLEAR
		case KEY_CLEAR:
#endif
			return NAV_BACK;

		default:
			return NAV_NONE;
	}
}
