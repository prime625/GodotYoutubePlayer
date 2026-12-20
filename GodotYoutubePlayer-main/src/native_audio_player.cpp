#include "native_audio_player.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

using namespace godot;

namespace {
Object *as_object(const Variant &p_value) {
    return p_value.get_type() == Variant::OBJECT ? static_cast<Object *>(p_value) : nullptr;
}

String get_java_exception(Object *p_wrapper) {
    if (!p_wrapper) return "JavaClassWrapper is unavailable.";
    Variant exception = p_wrapper->call("get_exception");
    Object *exception_object = as_object(exception);
    if (!exception_object) return "";
    return exception_object->call("toString").stringify();
}

void clear_java_exception(Object *p_wrapper) {
    if (p_wrapper) p_wrapper->call("get_exception");
}
}

NativeAudioPlayer::NativeAudioPlayer() {
    set_process(true);
}

void NativeAudioPlayer::_bind_methods() {
    ClassDB::bind_method(D_METHOD("is_available"), &NativeAudioPlayer::is_available);
    ClassDB::bind_method(D_METHOD("request_notification_permission"), &NativeAudioPlayer::request_notification_permission);
    ClassDB::bind_method(D_METHOD("play", "uri", "title", "artist", "artwork_uri"), &NativeAudioPlayer::play,
            DEFVAL(""), DEFVAL(""), DEFVAL(""));
    ClassDB::bind_method(D_METHOD("pause"), &NativeAudioPlayer::pause);
    ClassDB::bind_method(D_METHOD("resume"), &NativeAudioPlayer::resume);
    ClassDB::bind_method(D_METHOD("stop"), &NativeAudioPlayer::stop);
    ClassDB::bind_method(D_METHOD("seek", "seconds"), &NativeAudioPlayer::seek);
    ClassDB::bind_method(D_METHOD("set_volume", "volume"), &NativeAudioPlayer::set_volume);
    ClassDB::bind_method(D_METHOD("get_playback_state"), &NativeAudioPlayer::get_playback_state);
    ClassDB::bind_method(D_METHOD("get_current_position"), &NativeAudioPlayer::get_current_position);
    ClassDB::bind_method(D_METHOD("get_duration"), &NativeAudioPlayer::get_duration);
    ClassDB::bind_method(D_METHOD("get_last_error"), &NativeAudioPlayer::get_last_error);
    ClassDB::bind_method(D_METHOD("get_diagnostics"), &NativeAudioPlayer::get_diagnostics);

    ADD_SIGNAL(MethodInfo("playback_state_changed", PropertyInfo(Variant::INT, "state")));
    ADD_SIGNAL(MethodInfo("playback_progress", PropertyInfo(Variant::FLOAT, "position"), PropertyInfo(Variant::FLOAT, "duration")));
    ADD_SIGNAL(MethodInfo("playback_error", PropertyInfo(Variant::STRING, "message")));
    ADD_SIGNAL(MethodInfo("playback_finished"));
}

bool NativeAudioPlayer::_ensure_bridge(String &r_error) {
#ifndef ANDROID_ENABLED
    r_error = "NativeAudioPlayer is currently supported on Android only.";
    return false;
#else
    if (bridge_checked && bridge_available) return true;
    bridge_checked = true;

    Engine *engine = Engine::get_singleton();
    if (!engine || !engine->has_singleton("AndroidRuntime") || !engine->has_singleton("JavaClassWrapper")) {
        r_error = "Godot AndroidRuntime or JavaClassWrapper singleton is missing.";
        return false;
    }

    Object *runtime = engine->get_singleton("AndroidRuntime");
    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    java_wrapper = wrapper;
    activity = runtime->call("getActivity");

    String exception = get_java_exception(wrapper);
    if (!exception.is_empty() || !as_object(activity)) {
        r_error = "Could not access the Android Activity. " + exception;
        clear_java_exception(wrapper);
        return false;
    }

    Variant bridge_variant = wrapper->call("wrap", String("org.godotengine.godotyoutubeplayer.AudioPlaybackBridge"));
    exception = get_java_exception(wrapper);
    audio_bridge = bridge_variant;
    if (!exception.is_empty() || !as_object(audio_bridge)) {
        r_error = "AudioPlaybackBridge class is missing from the Android APK. Add the Java source and rebuild. " + exception;
        clear_java_exception(wrapper);
        return false;
    }

    clear_java_exception(wrapper);
    bridge_available = true;
    return true;
#endif
}

bool NativeAudioPlayer::is_available() {
    String error;
    return _ensure_bridge(error);
}

bool NativeAudioPlayer::request_notification_permission() {
    return _call_boolean_method("requestNotificationPermission");
}

bool NativeAudioPlayer::_call_boolean_method(const StringName &p_method, const Array &p_args) {
#ifdef ANDROID_ENABLED
    String error;
    if (!_ensure_bridge(error)) {
        last_error = error;
        emit_signal("playback_error", last_error);
        return false;
    }
    Object *bridge = as_object(audio_bridge);
    if (!bridge) {
        last_error = "AudioPlaybackBridge object is unavailable.";
        emit_signal("playback_error", last_error);
        return false;
    }

    Array args;
    args.push_back(activity);
    for (int i = 0; i < p_args.size(); ++i) args.push_back(p_args[i]);
    Variant result = bridge->callv(p_method, args);
    error = get_java_exception(as_object(java_wrapper));
    if (!error.is_empty()) {
        clear_java_exception(as_object(java_wrapper));
        last_error = "Android audio bridge error: " + error;
        emit_signal("playback_error", last_error);
        return false;
    }
    if (result.get_type() == Variant::BOOL) return bool(result);
    return true;
#else
    (void)p_method;
    (void)p_args;
    last_error = "NativeAudioPlayer is currently supported on Android only.";
    emit_signal("playback_error", last_error);
    return false;
#endif
}

bool NativeAudioPlayer::play(const String &p_uri, const String &p_title, const String &p_artist, const String &p_artwork_uri) {
    const String uri = p_uri.strip_edges();
    if (uri.is_empty()) {
        last_error = "An audio URI is required.";
        emit_signal("playback_error", last_error);
        return false;
    }

    const String lower_uri = uri.to_lower();
    if (lower_uri.contains("youtube.com/") || lower_uri.contains("youtu.be/") || lower_uri.contains("youtube-nocookie.com/") || lower_uri.contains("googlevideo.com/")) {
        last_error = "Enter a direct audio file/stream URI or an authorized local media URI. YouTube video/page URLs are not audio sources for this player.";
        emit_signal("playback_error", last_error);
        return false;
    }

    Array args;
    args.push_back(uri);
    args.push_back(p_title);
    args.push_back(p_artist);
    args.push_back(p_artwork_uri);
    const bool started = _call_boolean_method("play", args);
    if (started) {
        last_error = "";
    } else if (last_error.is_empty()) {
        last_error = "Could not start Android audio playback. Check the service declaration, foreground-service permissions, and Android Java source.";
        emit_signal("playback_error", last_error);
    }
    return started;
}

void NativeAudioPlayer::pause() { _call_boolean_method("pause"); }
void NativeAudioPlayer::resume() { _call_boolean_method("resume"); }
void NativeAudioPlayer::stop() { _call_boolean_method("stop"); }

void NativeAudioPlayer::seek(double p_seconds) {
    Array args;
    args.push_back(MAX(0.0, p_seconds));
    _call_boolean_method("seek", args);
}

void NativeAudioPlayer::set_volume(double p_volume) {
    Array args;
    args.push_back(CLAMP(p_volume, 0.0, 1.0));
    _call_boolean_method("setVolume", args);
}

String NativeAudioPlayer::_get_snapshot() const {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    Object *bridge = as_object(audio_bridge);
    if (!wrapper || !bridge) return String();
    Variant result = bridge->call("getSnapshot", activity);
    String exception = get_java_exception(wrapper);
    if (!exception.is_empty()) {
        clear_java_exception(wrapper);
        return String();
    }
    return result.get_type() == Variant::STRING ? String(result) : String();
#else
    return String();
#endif
}

void NativeAudioPlayer::_process(double p_delta) {
#ifdef ANDROID_ENABLED
    poll_accumulator += p_delta;
    if (poll_accumulator >= 0.25) {
        poll_accumulator = 0.0;
        _poll_snapshot();
    }
#else
    (void)p_delta;
#endif
}

void NativeAudioPlayer::_poll_snapshot() {
    const String snapshot = _get_snapshot();
    if (snapshot.is_empty()) return;
    const PackedStringArray fields = snapshot.split("|", true);
    if (fields.size() < 4) return;

    const int next_state = fields[0].to_int();
    const double next_position = MAX(0.0, fields[1].to_float());
    const double next_duration = MAX(0.0, fields[2].to_float());
    const String next_error = fields[3] == "-" ? String() : fields[3].uri_decode();

    const int previous_state = playback_state;
    if (next_state != playback_state) {
        playback_state = next_state;
        emit_signal("playback_state_changed", playback_state);
        if (playback_state == 4) emit_signal("playback_finished");
    }
    playback_position = next_position;
    playback_duration = next_duration;
    if (!next_error.is_empty() && next_error != last_error) {
        last_error = next_error;
        emit_signal("playback_error", last_error);
    } else if (next_state == 0 && previous_state != 0) {
        // An explicit stop from the service clears its previous error.
        last_error = "";
    }
    emit_signal("playback_progress", playback_position, playback_duration);
}

int NativeAudioPlayer::get_playback_state() const { return playback_state; }
double NativeAudioPlayer::get_current_position() const { return playback_position; }
double NativeAudioPlayer::get_duration() const { return playback_duration; }
String NativeAudioPlayer::get_last_error() const { return last_error; }

Dictionary NativeAudioPlayer::get_diagnostics() {
    Dictionary report;
    String error;
    report["available"] = _ensure_bridge(error);
#ifdef ANDROID_ENABLED
    report["platform"] = "Android";
#else
    report["platform"] = "Unsupported";
#endif
    report["bridge_class"] = bridge_available;
    report["state"] = playback_state;
    report["position"] = playback_position;
    report["duration"] = playback_duration;
    report["last_error"] = last_error.is_empty() ? error : last_error;
    return report;
}
