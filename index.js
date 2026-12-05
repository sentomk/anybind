"use strict";

const path = require("node:path");

/** Directory to add to the C++ include path (contains `anybind/anybind.h`). */
exports.include = path.join(__dirname, "include");
/** CMake module providing `anybind::anybind` and `anybind_add_module()`. */
exports.cmakeModule = path.join(__dirname, "cmake", "anybind.cmake");
exports.version = require("./package.json").version;
