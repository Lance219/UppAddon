#pragma once

#include <CtrlCore/CtrlCore.h>
#include <concepts>
#include <CoreExt/CoreExt.h>

#define IMAGECLASS CtrlExtImg
#define IMAGEFILE <CtrlCoreExt/ext.iml>
#include <Draw/iml_header.h>

namespace lz {

#include "bits/using_upp_names.h"

template <class T>
concept CtrlClass = std::derived_from<T, Upp::Ctrl>;

} // namespace lz
