#pragma once

// the build picks the device through targets/<name>/, which defines this
#if !defined(CORTISOL_OFFSETS_HPP)
#error "no target selected, build through CMake or the Makefile with CORTISOL_TARGET set"
#endif
#include CORTISOL_OFFSETS_HPP
