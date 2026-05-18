/*
	Copyright 2017 TeamWin
	This file is part of TWRP/TeamWin Recovery Project.

	TWRP is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	TWRP is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with TWRP.  If not, see <http://www.gnu.org/licenses/>.
*/

// slider.cpp - GUISlider object
// Pulled & ported from https://raw.github.com/agrabren/RecoverWin/master/gui/slider.cpp

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/mman.h>
#include <sys/types.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>
#include <stdlib.h>
#include "../data.hpp"

#include <string>

extern "C" {
#include "../twcommon.h"
}
#include "../minuitwrp/minui.h"

#include "rapidxml.hpp"
#include "objects.hpp"
#include "keynav.hpp"

GUISlider::GUISlider(xml_node<>* node) : GUIObject(node)
{
	xml_node<>* child;

	sAction = NULL;
	sSliderLabel = NULL;
	sSlider = NULL;
	sSliderUsed = NULL;
	sTouch = NULL;
	sTouchW = 20;

	if (!node)
	{
		LOGERR("GUISlider created without XML node\n");
		return;
	}

	// Load the resources
	child = FindNode(node, "resource");
	if (child)
	{
		sSlider = LoadAttrImage(child, "base");
		sSliderUsed = LoadAttrImage(child, "used");
		sTouch = LoadAttrImage(child, "touch");
	}

	// Load the text label
	sSliderLabel = new GUIText(node);
	if (sSliderLabel->Render() < 0)
	{
		delete sSliderLabel;
		sSliderLabel = NULL;
	}

	// Load the placement
	Placement TextPlacement = CENTER;
	LoadPlacement(FindNode(node, "placement"), &mRenderX, &mRenderY, &mRenderW, &mRenderH, &TextPlacement);

	if (sSlider && sSlider->GetResource()) {
		mRenderW = sSlider->GetWidth();
		mRenderH = sSlider->GetHeight();
	} else {
		mRenderW = mRenderH = 0;
	}
	if (TextPlacement == CENTER || TextPlacement == CENTER_X_ONLY) {
		mRenderX = mRenderX - (mRenderW / 2);
		if (TextPlacement == CENTER) {
			mRenderY = mRenderY - (mRenderH / 2);
		}
	}
	if (sSliderLabel) {
		int sTextX = mRenderX + (mRenderW / 2);
		int w, h;
		sSliderLabel->GetCurrentBounds(w, h);
		int sTextY = mRenderY + ((mRenderH - h) / 2);
		sSliderLabel->SetRenderPos(sTextX, sTextY);
		sSliderLabel->SetMaxWidth(mRenderW);
	}
	if (sTouch && sTouch->GetResource())
	{
		sTouchW = sTouch->GetWidth();  // Width of the "touch image" that follows the touch (arrow)
		sTouchH = sTouch->GetHeight(); // Height of the "touch image" that follows the touch (arrow)
	}

	//LOGINFO("mRenderW: %i mTouchW: %i\n", mRenderW, mTouchW);
	mActionX = mRenderX;
	mActionY = mRenderY;
	mActionW = mRenderW;
	mActionH = mRenderH;

	sAction = new GUIAction(node);

	sCurTouchX = mRenderX;
	sUpdate = 1;
	mHasKeyFocus = false;
	mSelectTapCount = 0;
	mFirstSelectTapMs = 0;
}

// Keyboard/remote slider confirm uses 3 short NAV_SELECT taps within a window.
// POWER drivers that emit rapid DOWN/UP bursts are still counted per UP event,
// so a held POWER will accumulate taps and confirm once 3 are seen.
static const int      TAP_CONFIRM_COUNT     = 3;
static const long long TAP_CONFIRM_WINDOW_MS = 3000;

GUISlider::~GUISlider()
{
	delete sAction;
	delete sSliderLabel;
}

int GUISlider::Render(void)
{
	if (!isConditionTrue())
		return 0;

	if (!sSlider || !sSlider->GetResource())
		return -1;

	// Draw the slider
	gr_blit(sSlider->GetResource(), 0, 0, mRenderW, mRenderH, mRenderX, mRenderY);

	// Draw the used
	if (sSliderUsed && sSliderUsed->GetResource() && sCurTouchX > mRenderX)
		gr_blit(sSliderUsed->GetResource(), 0, 0, sCurTouchX - mRenderX, mRenderH, mRenderX, mRenderY);

	// Draw the touch icon
	if (sTouch && sTouch->GetResource())
		gr_blit(sTouch->GetResource(), 0, 0, sTouchW, sTouchH, sCurTouchX, (mRenderY + ((mRenderH - sTouchH) / 2)));

	if (sSliderLabel) {
		int ret = sSliderLabel->Render();
		if (ret < 0)		return ret;
	}

	if (mHasKeyFocus) {
		const int sw = 2;
		gr_color(0, 153, 255, 255);
		gr_fill(mRenderX, mRenderY, mRenderW, sw);
		gr_fill(mRenderX, mRenderY + mRenderH - sw, mRenderW, sw);
		gr_fill(mRenderX, mRenderY, sw, mRenderH);
		gr_fill(mRenderX + mRenderW - sw, mRenderY, sw, mRenderH);
	}

	sUpdate = 0;
	return 0;
}

int GUISlider::Update(void)
{
	if (!isConditionTrue())
		return 0;

	// Expire stale tap window: if user paused too long between taps, reset
	// progress + visual so the next tap restarts the count.
	if (mSelectTapCount > 0 && mFirstSelectTapMs > 0) {
		struct timespec ts;
		clock_gettime(CLOCK_MONOTONIC, &ts);
		long long now_ms = (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;
		if (now_ms - mFirstSelectTapMs > TAP_CONFIRM_WINDOW_MS) {
			mSelectTapCount = 0;
			mFirstSelectTapMs = 0;
			sCurTouchX = mRenderX;
			sUpdate = 1;
		}
	}

	if (sUpdate)
		return 2;
	return 0;
}

int GUISlider::NotifyTouch(TOUCH_STATE state, int x, int y)
{
	if (!isConditionTrue())
		return -1;

	static bool dragging = false;

	switch (state)
	{
	case TOUCH_START:
		if (x >= mRenderX && x <= mRenderX + sTouchW &&
			y >= mRenderY && y <= mRenderY + mRenderH)
		{
			sCurTouchX = x - (sTouchW / 2);
			if (sCurTouchX < mRenderX)
				sCurTouchX = mRenderX;
			dragging = true;
		}
		break;

	case TOUCH_DRAG:
		if (!dragging)
			return 0;
		if (y < mRenderY - sTouchH || y > mRenderY + (sTouchH * 2))
		{
			sCurTouchX = mRenderX;
			dragging = false;
			sUpdate = 1;
			break;
		}
		sCurTouchX = x - (sTouchW / 2);
		if (sCurTouchX < mRenderX)
			sCurTouchX = mRenderX;
		if (sCurTouchX > mRenderX + mRenderW - sTouchW)
			sCurTouchX = mRenderX + mRenderW - sTouchW;
		sUpdate = 1;
		break;

	case TOUCH_RELEASE:
		if (!dragging)
			return 0;

		if (sCurTouchX >= mRenderX + mRenderW - sTouchW) {

#ifndef TW_NO_HAPTICS
			DataManager::Vibrate("tw_button_vibrate");
#endif

			sAction->doActions();
		}

		sCurTouchX = mRenderX;
		dragging = false;
		sUpdate = 1;
	case TOUCH_REPEAT:
	case TOUCH_HOLD:
		break;
	}
	return 0;
}

void GUISlider::SetKeyNavFocus(bool focus)
{
	mHasKeyFocus = focus;
	mSelectTapCount = 0;
	mFirstSelectTapMs = 0;
	if (!focus)
		sCurTouchX = mRenderX;
	sUpdate = 1;
}

int GUISlider::NotifyKey(int key, bool down)
{
	if (!isConditionTrue() || !mHasKeyFocus)
		return 1;
	KeyNavDirection nav = MapKeyToNav(key);

	// Any other nav key while a tap sequence is in progress resets it.
	if (nav != NAV_SELECT) {
		if (nav != NAV_NONE && mSelectTapCount > 0) {
			mSelectTapCount = 0;
			mFirstSelectTapMs = 0;
			sCurTouchX = mRenderX;
			sUpdate = 1;
		}
		return 1;
	}

	// Count taps on UP edge only. POWER's rapid DOWN/UP bursts each emit an UP,
	// so a held POWER will still accumulate taps and confirm at 3.
	if (down)
		return 0;

	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	long long now_ms = (long long)ts.tv_sec * 1000LL + ts.tv_nsec / 1000000LL;

	if (mSelectTapCount == 0 ||
	    (mFirstSelectTapMs > 0 && now_ms - mFirstSelectTapMs > TAP_CONFIRM_WINDOW_MS)) {
		mSelectTapCount = 1;
		mFirstSelectTapMs = now_ms;
	} else {
		mSelectTapCount++;
	}

	int progress = (mRenderW * mSelectTapCount) / TAP_CONFIRM_COUNT;
	int newX = mRenderX + progress;
	if (newX > mRenderX + mRenderW - sTouchW)
		newX = mRenderX + mRenderW - sTouchW;
	sCurTouchX = newX;
	sUpdate = 1;

	if (mSelectTapCount >= TAP_CONFIRM_COUNT) {
		if (sAction)
			sAction->doActions();
#ifndef TW_NO_HAPTICS
		DataManager::Vibrate("tw_button_vibrate");
#endif
		mSelectTapCount = 0;
		mFirstSelectTapMs = 0;
		sCurTouchX = mRenderX;
	}
	return 0;
}
