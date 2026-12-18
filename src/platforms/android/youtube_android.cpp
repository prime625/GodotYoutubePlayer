#include "youtube_android.h"

#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <cmath>

using namespace godot;

namespace {
Object *as_object(const Variant &v) {
    return v.get_type() == Variant::OBJECT ? (Object *)v : nullptr;
}

String java_exception(Object *wrapper) {
    if (!wrapper) return "JavaClassWrapper is unavailable.";
    Variant ex = wrapper->call("get_exception");
    Object *ex_obj = as_object(ex);
    if (!ex_obj) return "";
    Variant msg = ex_obj->call("toString");
    return msg.stringify();
}

void clear_exception(Object *wrapper) {
    if (wrapper) wrapper->call("get_exception");
}

Object *get_bridge(Object *wrapper, String &error) {
    if (!wrapper) {
        error = "JavaClassWrapper is unavailable.";
        return nullptr;
    }
    Variant bridge_v = wrapper->call("wrap", String("org.godotengine.godotyoutubeplayer.WebViewBridge"));
    error = java_exception(wrapper);
    Object *bridge = as_object(bridge_v);
    if (!error.is_empty() || !bridge) {
        if (error.is_empty()) error = "WebViewBridge class is missing from the Android application.";
        return nullptr;
    }
    return bridge;
}
}

namespace godot {

Dictionary youtube_android_get_diagnostics() {
    Dictionary diagnostics;
    diagnostics["android_runtime_singleton"] = false;
    diagnostics["java_class_wrapper_singleton"] = false;
    diagnostics["webview_bridge_class"] = false;
    diagnostics["webview_bridge_error"] = "";
#ifdef ANDROID_ENABLED
    Engine *engine = Engine::get_singleton();
    const bool has_runtime = engine && engine->has_singleton("AndroidRuntime");
    const bool has_wrapper = engine && engine->has_singleton("JavaClassWrapper");
    diagnostics["android_runtime_singleton"] = has_runtime;
    diagnostics["java_class_wrapper_singleton"] = has_wrapper;

    if (has_wrapper) {
        Object *wrapper = engine->get_singleton("JavaClassWrapper");
        String error;
        Object *bridge = get_bridge(wrapper, error);
        diagnostics["webview_bridge_class"] = bridge != nullptr && error.is_empty();
        diagnostics["webview_bridge_error"] = error;
        // JavaClassWrapper keeps the last Java exception until it is read.
        clear_exception(wrapper);
    } else {
        diagnostics["webview_bridge_error"] = "JavaClassWrapper singleton is missing.";
    }
#endif
    return diagnostics;
}

bool youtube_android_is_available() {
#ifdef ANDROID_ENABLED
    const Dictionary diagnostics = youtube_android_get_diagnostics();
    return bool(diagnostics.get("android_runtime_singleton", false))
            && bool(diagnostics.get("java_class_wrapper_singleton", false))
            && bool(diagnostics.get("webview_bridge_class", false));
#else
    return false;
#endif
}

Dictionary youtube_android_create_webview(Control *, Variant &activity, Variant &java_wrapper, Variant &decor_view, Variant &web_view, Variant &layout_params) {
    Dictionary out;
    out["ok"] = false;
#ifndef ANDROID_ENABLED
    out["error"] = "Android backend only.";
    return out;
#else
    Engine *engine = Engine::get_singleton();
    if (!engine->has_singleton("JavaClassWrapper") || !engine->has_singleton("AndroidRuntime")) {
        out["error"] = "AndroidRuntime or JavaClassWrapper singleton is missing.";
        return out;
    }

    Object *runtime = engine->get_singleton("AndroidRuntime");
    Object *wrapper = engine->get_singleton("JavaClassWrapper");
    java_wrapper = wrapper;
    activity = runtime->call("getActivity");
    String error = java_exception(wrapper);
    Object *act = as_object(activity);
    if (!error.is_empty() || !act) {
        out["error"] = "Could not obtain Android Activity. " + error;
        return out;
    }

    // All WebView-specific operations are deliberately kept inside this Java
    // helper. In particular, C++ never receives WebSettings, whose concrete
    // implementation is Chromium-internal and cannot safely be wrapped by
    // Godot's JavaClassWrapper on many Android WebView providers.
    Object *bridge = get_bridge(wrapper, error);
    if (!bridge) {
        out["error"] = "Could not load WebViewBridge. " + error +
            " Add android/src/main/java/org/godotengine/godotyoutubeplayer/WebViewBridge.java "
            "to the Android application source set and rebuild the APK.";
        return out;
    }

    web_view = bridge->call("create", activity);
    error = java_exception(wrapper);
    Object *wv = as_object(web_view);
    if (!error.is_empty() || !wv) {
        out["error"] = "WebViewBridge.create() failed. " + error;
        return out;
    }

    Variant window = act->call("getWindow");
    Object *win = as_object(window);
    decor_view = win ? win->call("getDecorView") : Variant();
    if (!as_object(decor_view)) {
        bridge->call("remove", activity, web_view);
        clear_exception(wrapper);
        web_view = Variant();
        out["error"] = "Activity window decor view is unavailable.";
        return out;
    }

    layout_params = Variant(); // LayoutParams are created and owned by Java helper.
    out["ok"] = true;
    return out;
#endif
}

void youtube_android_remove_webview(const Variant &activity, const Variant &java_wrapper,
                                    const Variant &, const Variant &web_view) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (bridge && as_object(web_view)) {
        bridge->call("remove", activity, web_view);
        clear_exception(wrapper);
    }
#endif
}

void youtube_android_pause_webview(const Variant &java_wrapper, const Variant &web_view) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (bridge && as_object(web_view)) {
        bridge->call("pause", web_view);
        clear_exception(wrapper);
    }
#endif
}

void youtube_android_resume_webview(const Variant &java_wrapper, const Variant &web_view) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (bridge && as_object(web_view)) {
        bridge->call("resume", web_view);
        clear_exception(wrapper);
    }
#endif
}

String youtube_android_set_rect(const Rect2 &r, const Vector2 &vp_size, const Variant &java_wrapper, const Variant &, const Variant &web_view, Variant &, bool visible) {
#ifdef ANDROID_ENABLED
    Object *wv = as_object(web_view);
    Object *wrapper = as_object(java_wrapper);
    if (!wv || !wrapper) return "RECT SYNC skipped: WebView or Java wrapper is unavailable.";
    if (vp_size.x <= 0 || vp_size.y <= 0) {
        return "RECT SYNC skipped: invalid viewport size=" + String::num(vp_size.x)
                + "x" + String::num(vp_size.y) + ".";
    }

    Object *runtime = Engine::get_singleton()->get_singleton("AndroidRuntime");
    Variant activity = runtime ? runtime->call("getActivity") : Variant();
    Object *act = as_object(activity);
    if (!act) return "RECT SYNC skipped: Android Activity is unavailable.";

    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (!bridge) return "RECT SYNC failed to resolve WebViewBridge: " + error;

    Variant window = act->call("getWindow");
    Object *win = as_object(window);
    Variant decor_v = win ? win->call("getDecorView") : Variant();
    Object *decor = as_object(decor_v);
    if (!decor) return "RECT SYNC skipped: Activity decor is unavailable.";

    const int decor_w = (int)decor->call("getWidth");
    const int decor_h = (int)decor->call("getHeight");
    if (decor_w <= 0 || decor_h <= 0) {
        return "RECT SYNC skipped: decor has invalid size=" + itos(decor_w) + "x" + itos(decor_h) + ".";
    }

    const double sx = (double)decor_w / vp_size.x;
    const double sy = (double)decor_h / vp_size.y;
    const int x = (int)std::lround(r.position.x * sx);
    const int y = (int)std::lround(r.position.y * sy);
    const int w = MAX(1, (int)std::lround(r.size.x * sx));
    const int h = MAX(1, (int)std::lround(r.size.y * sy));
    const String before = "RECT SYNC: control=" + String::num(r.position.x) + "," + String::num(r.position.y)
            + " " + String::num(r.size.x) + "x" + String::num(r.size.y)
            + "; viewport=" + String::num(vp_size.x) + "x" + String::num(vp_size.y)
            + "; decor=" + itos(decor_w) + "x" + itos(decor_h)
            + "; scale=" + String::num(sx, 4) + "," + String::num(sy, 4)
            + "; androidRect=" + itos(x) + "," + itos(y) + " " + itos(w) + "x" + itos(h)
            + "; visible=" + (visible ? "true" : "false");

    bridge->call("setRect", activity, web_view, x, y, w, h, visible);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        clear_exception(wrapper);
        return before + String("; JAVA EXCEPTION=") + error;
    }
    return before + String("; Java setRect call completed.");
#else
    return "RECT SYNC unavailable outside Android.";
#endif
}

String youtube_android_make_embed_html(const String &video_id) {
    String safe_id = video_id.replace("&", "").replace("\"", "").replace("'", "").replace("<", "").replace(">", "");
    return String("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no'>") +
        "<meta name='referrer' content='strict-origin-when-cross-origin'>" +
        "<style>html,body,#player{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#000}" +
        "</style></head><body>" +
        "<div id='player'></div><script>" +
        "console.log('GYP: embed document loaded; href='+window.location.href+'; referrer='+document.referrer+'; video=" + safe_id + "');" +
        "var ytPlayer;window.__gypState=-2;window.__gypReady=0;window.__gypErrorCode=0;window.__gypErrorMessage='';" +
        "function gypEncode(value){try{var encoded=encodeURIComponent(value||'');return encoded.length?encoded:'-';}catch(e){return '-';}}" +
        "function gypSendPlaybackSnapshot(){var p=window.ytPlayer,s=-2,c=0,d=0,v=100,m=0;" +
        "try{if(p){s=p.getPlayerState();c=p.getCurrentTime();d=p.getDuration();v=p.getVolume();m=p.isMuted()?1:0;}}catch(e){}" +
        "window.__gypState=s;var payload=[s,Number(c||0).toFixed(3),Number(d||0).toFixed(3),v,m,window.__gypErrorCode,window.__gypReady,gypEncode(window.__gypErrorMessage)].join('|');" +
        "try{if(window.GodotYouTubeNative&&GodotYouTubeNative.onPlaybackUpdate)GodotYouTubeNative.onPlaybackUpdate(payload);}catch(e){}" +
        "try{if(window.webkit&&window.webkit.messageHandlers&&window.webkit.messageHandlers.godotYouTube)window.webkit.messageHandlers.godotYouTube.postMessage(payload);}catch(e){}" +
        "}" +
        "function gypReportError(code,message){window.__gypErrorCode=Number(code)||-1;window.__gypErrorMessage=String(message||'');console.error('GYP playback error '+window.__gypErrorCode+': '+window.__gypErrorMessage);gypSendPlaybackSnapshot();}" +
        "window.onerror=function(message,source,line,column,error){gypReportError(-1,String(message)+' at '+source+':'+line+':'+column);};" +
        "function onYouTubeIframeAPIReady(){console.log('GYP: YouTube iframe API ready');" +
        "ytPlayer=new YT.Player('player',{width:'100%',height:'100%',videoId:'" + safe_id +
        "',playerVars:{playsinline:1,controls:1,rel:0,fs:1,disablekb:0,enablejsapi:1,origin:'__GYP_APP_ORIGIN__',widget_referrer:'__GYP_APP_ORIGIN__'},events:{" +
        "onReady:function(){window.__gypReady=1;console.log('GYP: YouTube player ready');gypSendPlaybackSnapshot();}," +
        "onStateChange:function(e){gypSendPlaybackSnapshot();}," +
        "onError:function(e){gypReportError(e.data,'');},onAutoplayBlocked:function(){gypReportError(-3,'The embedded player blocked scripted playback. Tap Play inside the YouTube player.');}" +
        "}});}" +
        "setInterval(gypSendPlaybackSnapshot,500);" +
        "setTimeout(function(){if(!window.YT||!YT.Player)gypReportError(-1,'YouTube IFrame Player API did not load within 15 seconds');},15000);" +
        "</script><script src='https://www.youtube.com/iframe_api' onerror='gypReportError(-1,\"Failed to load the YouTube IFrame Player API script\")'></script></body></html>";
}

void youtube_android_load_html(const Variant &java_wrapper, const Variant &web_view, const String &html) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (!bridge || !as_object(web_view)) return;
    bridge->call("loadHtml", web_view, html);
    clear_exception(wrapper);
#endif
}

void youtube_android_eval_javascript(const Variant &java_wrapper, const Variant &web_view, const String &script) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (!bridge || !as_object(web_view)) return;
    bridge->call("evaluate", web_view, script);
    clear_exception(wrapper);
#endif
}

String youtube_android_get_playback_snapshot(const Variant &java_wrapper, const Variant &web_view) {
#ifdef ANDROID_ENABLED
    Object *wrapper = as_object(java_wrapper);
    String error;
    Object *bridge = get_bridge(wrapper, error);
    if (!bridge || !as_object(web_view)) return String();
    Variant result = bridge->call("getPlaybackSnapshot", web_view);
    error = java_exception(wrapper);
    if (!error.is_empty()) {
        clear_exception(wrapper);
        return String();
    }
    if (result.get_type() != Variant::STRING) return String();
    return String(result);
#else
    return String();
#endif
}


} // namespace godot
