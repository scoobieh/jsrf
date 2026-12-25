#pragma once

// Include the C++/CX projection before native COM/DirectX headers.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <collection.h>
#include <ppltasks.h>
#include <Windows.h>
#include <Windows.ApplicationModel.h>
#include <Windows.ApplicationModel.Core.h>
#include <Windows.ApplicationModel.Activation.h>
#include <Windows.Foundation.h>
#include <Windows.Gaming.Input.h>
#include <Windows.Graphics.Display.h>
#include <Windows.Storage.h>
#include <Windows.Storage.Streams.h>
#include <Windows.System.h>
#include <Windows.UI.Core.h>
#include <Windows.UI.Input.h>
