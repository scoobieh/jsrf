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
// C++/CX gets Windows Runtime types from metadata (/ZW + /FU). Do not include the
// ABI Windows.*.h headers here: they redeclare IAsyncInfo/AsyncStatus globally and
// make the projected names ambiguous.
