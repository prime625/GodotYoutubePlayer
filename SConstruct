#!/usr/bin/env python
import os
from SCons.Script import ARGUMENTS, Glob, SConscript

godot_cpp_dir = os.environ.get("GODOT_CPP_DIR", "godot-cpp")
if not os.path.isdir(godot_cpp_dir):
    raise RuntimeError("godot-cpp not found. Clone godot-cpp into ./godot-cpp.")

platform = ARGUMENTS.get("platform", "android")
env = SConscript(os.path.join(godot_cpp_dir, "SConstruct"))
env.Append(CPPPATH=["src"])

if platform == "android":
    sources = Glob("src/*.cpp") + Glob("src/platforms/android/*.cpp")
    library = env.SharedLibrary(target="bin/android/libgodot_youtube_player", source=sources)
elif platform == "ios":
    # iOS builds are produced on macOS with Xcode's Apple Clang toolchain.
    # Register SCons' Objective-C++ builder for the .mm backend.
    env.Tool("objcxx")
    sources = Glob("src/*.cpp") + Glob("src/platforms/ios/*.mm")
    env.Append(OBJCXXFLAGS=["-fobjc-arc"])
    env.Append(LINKFLAGS=["-framework", "UIKit", "-framework", "WebKit"])
    env.Replace(SHLIBSUFFIX=".dylib")
    library = env.SharedLibrary(target="bin/ios/libgodot_youtube_player", source=sources)
else:
    raise RuntimeError("Supported platforms: android, ios.")

Default(library)