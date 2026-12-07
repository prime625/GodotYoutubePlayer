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
    # iOS needs shared/PIC object files for the final dynamic library.
    cpp_sources = env.SharedObject(source=Glob("src/*.cpp"))

    objcxx_env = env.Clone()
    objcxx_env.Append(CXXFILESUFFIXES=[".mm"])
    objcxx_env.Append(CXXFLAGS=["-fobjc-arc"])
    objcxx_sources = objcxx_env.SharedObject(source=Glob("src/platforms/ios/*.mm"))

    sources = cpp_sources + objcxx_sources
    # Explicitly link the Apple frameworks used by the Objective-C++ backend.
    # Foundation provides NSString/NSThread; CoreGraphics provides CGRectZero.
    env.Append(LINKFLAGS=[
        "-framework", "Foundation",
        "-framework", "CoreGraphics",
        "-framework", "UIKit",
        "-framework", "WebKit",
    ])
    env.Replace(SHLIBSUFFIX=".dylib")
    library = env.SharedLibrary(target="bin/ios/libgodot_youtube_player", source=sources)
else:
    raise RuntimeError("Supported platforms: android, ios.")

Default(library)
