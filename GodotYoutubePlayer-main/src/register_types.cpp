#include "register_types.h"
#include "youtube_player.h"
#include "native_audio_player.h"
#include <godot_cpp/godot.hpp>
using namespace godot;
void initialize_youtube_player(ModuleInitializationLevel level) {
    if (level == MODULE_INITIALIZATION_LEVEL_SCENE) {
        ClassDB::register_class<YouTubePlayer>();
        ClassDB::register_class<NativeAudioPlayer>();
    }
}
void uninitialize_youtube_player(ModuleInitializationLevel) {}
extern "C" {
GDExtensionBool GDE_EXPORT youtube_player_library_init(GDExtensionInterfaceGetProcAddress get_proc_address, GDExtensionClassLibraryPtr library, GDExtensionInitialization *initialization) {
    GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
    init.register_initializer(initialize_youtube_player);
    init.register_terminator(uninitialize_youtube_player);
    init.set_minimum_library_initialization_level(MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
}