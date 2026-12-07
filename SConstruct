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
    # SCons does not ship an "objcxx" tool module. Compile Objective-C++
    # through the existing C++ toolchain, adding .mm as a C++ source suffix.
    # Keep ARC enabled only for the .mm backend; applying it to ordinary .cpp
    # files makes Apple Clang reject the compilation.
    cpp_sources = env.Object(source=Glob("src/*.cpp"))

    objcxx_env = env.Clone()
    objcxx_env.Append(CXXFILESUFFIXES=[".mm"])
    objcxx_env.Append(CXXFLAGS=["-fobjc-arc"])
    objcxx_sources = objcxx_env.Object(source=Glob("src/platforms/ios/*.mm"))

    sources = cpp_sources + objcxx_sources
    env.Append(LINKFLAGS=["-framework", "UIKit", "-framework", "WebKit"])
    env.Replace(SHLIBSUFFIX=".dylib")
    library = env.SharedLibrary(target="bin/ios/libgodot_youtube_player", source=sources)
else:
    raise RuntimeError("Supported platforms: android, ios.")

Default(library)
