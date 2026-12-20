#import "youtube_ios.h"
#import <UIKit/UIKit.h>
#import <WebKit/WebKit.h>
#import <objc/runtime.h>
#include <dispatch/dispatch.h>

static char gypPlaybackHandlerAssociationKey;

@interface GYPPlaybackScriptHandler : NSObject <WKScriptMessageHandler>
@property(nonatomic, copy) NSString *snapshot;
@property(nonatomic) NSUInteger rectRequest;
@end

@implementation GYPPlaybackScriptHandler
- (instancetype)init {
    self = [super init];
    if (self) _snapshot = @"-2|0|0|100|0|0|0|-";
    return self;
}
- (void)userContentController:(WKUserContentController *)userContentController
      didReceiveScriptMessage:(WKScriptMessage *)message {
    (void)userContentController;
    if (![message.name isEqualToString:@"godotYouTube"] || ![message.body isKindOfClass:[NSString class]]) return;
    NSString *value = (NSString *)message.body;
    if (value.length > 4096) return;
    @synchronized (self) { self.snapshot = value; }
}
@end

namespace godot {
namespace {
static UIWindow *gyp_find_host_window() {
    UIApplication *application = UIApplication.sharedApplication;
    if (@available(iOS 13.0, *)) {
        for (UIScene *scene in application.connectedScenes) {
            if (![scene isKindOfClass:[UIWindowScene class]]) continue;
            UIWindowScene *window_scene = (UIWindowScene *)scene;
            for (UIWindow *window in window_scene.windows) if (window.isKeyWindow) return window;
            if (window_scene.windows.count > 0) return window_scene.windows.firstObject;
        }
    }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    return application.keyWindow;
#pragma clang diagnostic pop
}
static WKWebView *gyp_webview(void *handle) { return handle ? (__bridge WKWebView *)handle : nil; }
static NSString *gyp_nsstring(const String &value) {
    CharString utf8 = value.utf8();
    return [NSString stringWithUTF8String:utf8.get_data()];
}
static String gyp_embed_html(const String &p_video_id) {
    String id = p_video_id.replace("&", "").replace("\"", "").replace("'", "").replace("<", "").replace(">", "");
    return String("<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no'>") +
        "<meta name='referrer' content='strict-origin-when-cross-origin'><style>html,body,#player{margin:0;padding:0;width:100%;height:100%;overflow:hidden;background:#000}</style></head><body>" +
        "<div id='player'></div><script>var ytPlayer;window.__gypState=-2;window.__gypReady=0;window.__gypErrorCode=0;window.__gypErrorMessage='';" +
        "function gypEncode(value){try{var encoded=encodeURIComponent(value||'');return encoded.length?encoded:'-';}catch(e){return '-';}}" +
        "function gypSendPlaybackSnapshot(){var p=window.ytPlayer,s=-2,c=0,d=0,v=100,m=0;" +
        "try{if(p){s=p.getPlayerState();c=p.getCurrentTime();d=p.getDuration();v=p.getVolume();m=p.isMuted()?1:0;}}catch(e){}" +
        "window.__gypState=s;var payload=[s,Number(c||0).toFixed(3),Number(d||0).toFixed(3),v,m,window.__gypErrorCode,window.__gypReady,gypEncode(window.__gypErrorMessage)].join('|');" +
        "try{if(window.GodotYouTubeNative&&GodotYouTubeNative.onPlaybackUpdate)GodotYouTubeNative.onPlaybackUpdate(payload);}catch(e){}" +
        "try{if(window.webkit&&window.webkit.messageHandlers&&window.webkit.messageHandlers.godotYouTube)window.webkit.messageHandlers.godotYouTube.postMessage(payload);}catch(e){}" +
        "}" +
        "function gypReportError(code,message){window.__gypErrorCode=Number(code)||-1;window.__gypErrorMessage=String(message||'');console.error('GYP playback error '+window.__gypErrorCode+': '+window.__gypErrorMessage);gypSendPlaybackSnapshot();}" +
        "window.onerror=function(message,source,line,column,error){gypReportError(-1,String(message)+' at '+source+':'+line+':'+column);};" +
        "function onYouTubeIframeAPIReady(){ytPlayer=new YT.Player('player',{width:'100%',height:'100%',videoId:'" + id +
        "',playerVars:{playsinline:1,controls:1,rel:0,fs:1,disablekb:0,enablejsapi:1},events:{" +
        "onReady:function(){window.__gypReady=1;gypSendPlaybackSnapshot();},onStateChange:function(e){gypSendPlaybackSnapshot();}," +
        "onError:function(e){gypReportError(e.data,'');},onAutoplayBlocked:function(){gypReportError(-3,'The embedded player blocked scripted playback. Tap Play inside the YouTube player.');}}});}" +
        "setInterval(gypSendPlaybackSnapshot,500);setTimeout(function(){if(!window.YT||!YT.Player)gypReportError(-1,'YouTube IFrame Player API did not load within 15 seconds');},15000);" +
        "</script><script src='https://www.youtube.com/iframe_api' onerror='gypReportError(-1,\"Failed to load the YouTube IFrame Player API script\")'></script></body></html>";
}
}

void *youtube_ios_create_webview(String &r_error) {
    __block WKWebView *created_view = nil;
    __block NSString *error = nil;
    void (^create_block)(void) = ^{
        UIWindow *window = gyp_find_host_window();
        UIView *host = window.rootViewController.view;
        if (!window || !host) { error = @"Could not locate the active Godot iOS host view."; return; }
        WKWebViewConfiguration *configuration = [[WKWebViewConfiguration alloc] init];
        GYPPlaybackScriptHandler *playback_handler = [[GYPPlaybackScriptHandler alloc] init];
        [configuration.userContentController addScriptMessageHandler:playback_handler name:@"godotYouTube"];
        configuration.allowsInlineMediaPlayback = YES;
        if (@available(iOS 10.0, *)) configuration.mediaTypesRequiringUserActionForPlayback = WKAudiovisualMediaTypeNone;
        WKWebView *view = [[WKWebView alloc] initWithFrame:CGRectZero configuration:configuration];
        objc_setAssociatedObject(view, &gypPlaybackHandlerAssociationKey,
                playback_handler, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        view.opaque = NO;
        view.backgroundColor = UIColor.blackColor;
        view.scrollView.backgroundColor = UIColor.blackColor;
        view.scrollView.scrollEnabled = NO;
        view.scrollView.contentInsetAdjustmentBehavior = UIScrollViewContentInsetAdjustmentNever;
        [host addSubview:view];
        [host bringSubviewToFront:view];
        created_view = view;
    };
    if (NSThread.isMainThread) create_block(); else dispatch_sync(dispatch_get_main_queue(), create_block);
    if (!created_view) {
        r_error = String::utf8(error ? error.UTF8String : "WKWebView creation failed.");
        return nullptr;
    }
    r_error = String();
    return (__bridge_retained void *)created_view;
}

void youtube_ios_remove_webview(void *handle) {
    if (!handle) return;
    WKWebView *view = gyp_webview(handle);
    void (^remove_block)(void) = ^{
        [view stopLoading];
        [view.configuration.userContentController removeScriptMessageHandlerForName:@"godotYouTube"];
        objc_setAssociatedObject(view, &gypPlaybackHandlerAssociationKey, nil, OBJC_ASSOCIATION_RETAIN_NONATOMIC);
        [view loadHTMLString:@"" baseURL:nil];
        [view removeFromSuperview];
    };
    if (NSThread.isMainThread) remove_block(); else dispatch_sync(dispatch_get_main_queue(), remove_block);
    CFBridgingRelease(handle);
}

void youtube_ios_set_rect(void *handle, const Rect2 &rect, const Vector2 &viewport_size, bool visible) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    GYPPlaybackScriptHandler *handler = (GYPPlaybackScriptHandler *)objc_getAssociatedObject(
            view, &gypPlaybackHandlerAssociationKey);
    NSUInteger request = 0;
    if (handler) {
        @synchronized (handler) { request = ++handler.rectRequest; }
    }
    const CGRect r = CGRectMake(rect.position.x, rect.position.y, rect.size.x, rect.size.y);
    const CGSize vp = CGSizeMake(viewport_size.x, viewport_size.y);
    __block BOOL applied = NO;
    void (^layout_block)(void) = ^{
        if (applied) return;
        applied = YES;
        if (handler) {
            @synchronized (handler) {
                if (handler.rectRequest != request) return;
            }
        }
        UIView *host = view.superview;
        if (!host) return;
        CGSize host_size = host.bounds.size;
        CGFloat sx = vp.width > 0.0 ? host_size.width / vp.width : 1.0;
        CGFloat sy = vp.height > 0.0 ? host_size.height / vp.height : 1.0;
        view.frame = CGRectMake(r.origin.x * sx, r.origin.y * sy, r.size.width * sx, r.size.height * sy);
        view.hidden = !visible || r.size.width <= 0.0 || r.size.height <= 0.0;
        if (!view.hidden) [host bringSubviewToFront:view];
    };
    if (visible) {
        if (NSThread.isMainThread) layout_block(); else dispatch_async(dispatch_get_main_queue(), layout_block);
    } else {
        // Wait for the IFrame API pause command before hiding the native view.
        // A short fallback prevents a stalled WebKit callback from leaving it visible.
        void (^pause_and_hide)(void) = ^{
            [view evaluateJavaScript:@"if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();"
                    completionHandler:^(id result, NSError *error) {
                        (void)result;
                        (void)error;
                        dispatch_async(dispatch_get_main_queue(), layout_block);
                    }];
        };
        if (NSThread.isMainThread) pause_and_hide();
        else dispatch_async(dispatch_get_main_queue(), pause_and_hide);
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, 250 * NSEC_PER_MSEC),
                dispatch_get_main_queue(), layout_block);
    }
}

void youtube_ios_load_video(void *handle, const String &video_id) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    NSString *html = gyp_nsstring(gyp_embed_html(video_id));
    GYPPlaybackScriptHandler *handler = (GYPPlaybackScriptHandler *)objc_getAssociatedObject(
            view, &gypPlaybackHandlerAssociationKey);
    if (handler) {
        @synchronized (handler) { handler.snapshot = @"-2|0|0|100|0|0|0|-"; }
    }
    dispatch_async(dispatch_get_main_queue(), ^{ [view loadHTMLString:html baseURL:[NSURL URLWithString:@"https://www.youtube.com"]]; });
}
void youtube_ios_eval_javascript(void *handle, const String &script) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    NSString *js = gyp_nsstring(script);
    dispatch_async(dispatch_get_main_queue(), ^{ [view evaluateJavaScript:js completionHandler:nil]; });
}
String youtube_ios_get_playback_snapshot(void *handle) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return String();
    GYPPlaybackScriptHandler *handler = (GYPPlaybackScriptHandler *)objc_getAssociatedObject(
            view, &gypPlaybackHandlerAssociationKey);
    if (!handler) return String();
    NSString *snapshot = nil;
    @synchronized (handler) { snapshot = [handler.snapshot copy]; }
    return String::utf8(snapshot ? snapshot.UTF8String : "");
}
void youtube_ios_pause(void *handle) { youtube_ios_eval_javascript(handle, "if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();"); }
void youtube_ios_resume(void *handle) {
    WKWebView *view = gyp_webview(handle);
    if (!view) return;
    // Visibility is owned by the Godot Control rectangle. Do not unhide here:
    // the Control may intentionally remain hidden while the app resumes.
    dispatch_async(dispatch_get_main_queue(), ^{ [view setNeedsLayout]; });
}
} // namespace godot
