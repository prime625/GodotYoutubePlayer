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
else:
    raise RuntimeError("This first milestone currently builds Android only.")

Default(library)