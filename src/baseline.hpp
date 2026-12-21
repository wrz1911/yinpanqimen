#pragma once

// 硬基线：C++26（与 libliui、libqimen、tyme4cpp 一致）。
//
// CMake 用 `-include` 把这个头文件强制带进每一个翻译单元：标准不够就在编译的
// 第一行失败，而不是悄悄降级成 C++23 / C++20。
//
// 判据用 __cplusplus：Clang 23 与 GCC 16 在 `-std=c++26` 下都报 202400L，
// 在 `-std=c++23` 下报 202302L。不用 __cpp_static_assert 之类的特性宏——
// Clang 在 C++23 模式下也把它报成 C++26 的值（202306L），区分不出来。

#if !defined(__cplusplus) || __cplusplus < 202400L
#error "yinpanqimen 的硬基线是 C++26：需要 -std=c++26（Clang 23+ / GCC 16+）。"
#endif
