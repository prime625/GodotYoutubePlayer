#ifndef GODOT_YOUTUBE_IOS_H
#define GODOT_YOUTUBE_IOS_H
#include <godot_cpp/variant/string.hpp>
#include <godot_cpp/variant/rect2.hpp>
#include <godot_cpp/variant/vector2.hpp>
namespace godot {
void *youtube_ios_create_webview(String &r_error);
void youtube_ios_remove_webview(void *p_web_view);
void youtube_ios_set_rect(void *p_web_view, const Rect2 &p_rect, const Vector2 &p_viewport_size, bool p_visible);
void youtube_ios_load_video(void *p_web_view, const String &p_video_id);
void youtube_ios_eval_javascript(void *p_web_view, const String &p_script);
String youtube_ios_get_playback_snapshot(void *p_web_view);
void youtube_ios_pause(void *p_web_view);
void youtube_ios_resume(void *p_web_view);
}
#endif
