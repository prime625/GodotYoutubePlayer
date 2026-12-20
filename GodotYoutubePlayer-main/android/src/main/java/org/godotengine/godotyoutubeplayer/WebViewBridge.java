package org.godotengine.godotyoutubeplayer;

import android.app.Activity;
import android.os.Build;
import android.os.Process;
import android.os.Looper;
import android.os.IBinder;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.view.Gravity;
import android.view.WindowManager;
import android.graphics.PixelFormat;
import android.webkit.ConsoleMessage;
import android.webkit.SslErrorHandler;
import android.net.http.SslError;
import android.webkit.WebChromeClient;
import android.webkit.JavascriptInterface;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;

import java.util.Map;
import java.util.WeakHashMap;
import java.util.concurrent.atomic.AtomicBoolean;

/**
 * Source-level Android bridge. Compiled directly into the host APK; no AAR.
 * Production bridge. Warnings and errors are written to Logcat with the
 * GodotYouTubePlayer tag. Compiled directly into the host APK; no AAR.
 */
public final class WebViewBridge {
    private static final String TAG = "GodotYouTubePlayer";
    private static boolean dataDirectoryConfigured = false;
    private static final Map<WebView, WindowManager> PANEL_WINDOWS = new WeakHashMap<>();
    private static final Map<WebView, WindowManager.LayoutParams> PANEL_PARAMS = new WeakHashMap<>();
    private static final Map<WebView, PlaybackReporter> PLAYBACK_REPORTERS = new WeakHashMap<>();
    private static final Map<WebView, Integer> RECT_REQUESTS = new WeakHashMap<>();
    private static final Map<WebView, Integer> LIFECYCLE_REQUESTS = new WeakHashMap<>();
    private static final String EMPTY_PLAYBACK_SNAPSHOT = "-2|0|0|100|0|0|0|-";

    /** Receives only a compact text snapshot from the embedded YouTube page. */
    public static final class PlaybackReporter {
        private volatile String snapshot = EMPTY_PLAYBACK_SNAPSHOT;

        @JavascriptInterface
        public void onPlaybackUpdate(String value) {
            if (value != null && value.length() <= 4096) snapshot = value;
        }

        String getSnapshot() { return snapshot; }
        void reset() { snapshot = EMPTY_PLAYBACK_SNAPSHOT; }
    }

    // Keep production Logcat quiet while retaining actionable warnings/errors.
    private static void report(int priority, String message) {
        if (priority >= Log.WARN) Log.println(priority, TAG, message);
    }

    private static WindowManager.LayoutParams makePanelParams(int width, int height, int x, int y, IBinder token) {
        WindowManager.LayoutParams params = new WindowManager.LayoutParams(
                Math.max(1, width), Math.max(1, height),
                WindowManager.LayoutParams.TYPE_APPLICATION_PANEL,
                WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE
                        | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN
                        | WindowManager.LayoutParams.FLAG_HARDWARE_ACCELERATED,
                PixelFormat.TRANSLUCENT);
        params.gravity = Gravity.TOP | Gravity.LEFT;
        params.x = x;
        params.y = y;
        params.token = token;
        params.setTitle("GodotYouTubePlayer video overlay");
        return params;
    }

    private WebViewBridge() {}

    private static int nextRequest(Map<WebView, Integer> requests, WebView view) {
        synchronized (requests) {
            int next = requests.containsKey(view) ? requests.get(view) + 1 : 1;
            requests.put(view, next);
            return next;
        }
    }

    private static boolean isCurrentRequest(Map<WebView, Integer> requests, WebView view, int request) {
        synchronized (requests) {
            Integer current = requests.get(view);
            return current != null && current == request;
        }
    }

    public static WebView create(Activity activity) {
        if (activity == null) throw new IllegalArgumentException("Activity is null");

        if (Build.VERSION.SDK_INT >= 28 && !dataDirectoryConfigured) {
            synchronized (WebViewBridge.class) {
                if (!dataDirectoryConfigured) {
                    WebView.setDataDirectorySuffix("gyp_" + Process.myPid());
                    dataDirectoryConfigured = true;
                }
            }
        }

        report(Log.INFO, "Creating WebView. SDK=" + Build.VERSION.SDK_INT + ", pid=" + Process.myPid());
        WebView view = new WebView(activity);
        PlaybackReporter reporter = new PlaybackReporter();
        view.addJavascriptInterface(reporter, "GodotYouTubeNative");
        synchronized (PLAYBACK_REPORTERS) {
            PLAYBACK_REPORTERS.put(view, reporter);
        }
        WebSettings settings = view.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        // Godot's custom Play button calls the IFrame API through JavaScript.
        // That call is not a native WebView touch event, so requiring a WebView
        // gesture can leave media playback silent or blocked.
        settings.setMediaPlaybackRequiresUserGesture(false);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        settings.setJavaScriptCanOpenWindowsAutomatically(false);
        settings.setSupportMultipleWindows(false);
        view.setBackgroundColor(0xFF000000);
        // Keep WebView composited as a hardware-accelerated view above Godot's
        // render view. This is particularly important for embedded video.
        view.setLayerType(View.LAYER_TYPE_HARDWARE, null);
        view.setFocusable(true);
        view.setFocusableInTouchMode(true);

        view.setWebViewClient(new WebViewClient() {
            @Override
            public void onPageStarted(WebView webView, String url, android.graphics.Bitmap favicon) {
                report(Log.INFO, "Page started: " + url);
            }

            @Override
            public void onPageFinished(WebView webView, String url) {
                report(Log.INFO, "Page finished: " + url);
            }

            @Override
            public void onReceivedError(WebView webView, WebResourceRequest request, WebResourceError error) {
                if (request != null && request.isForMainFrame()) {
                    report(Log.ERROR, "Main-frame load error: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                } else if (request != null) {
                    report(Log.WARN, "Resource load error: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                }
            }

            @Override
            public void onReceivedHttpError(WebView webView, WebResourceRequest request,
                                            android.webkit.WebResourceResponse response) {
                report(Log.ERROR, "HTTP " + response.getStatusCode() + " for " + request.getUrl());
            }

            @Override
            public void onReceivedSslError(WebView webView, SslErrorHandler handler, SslError error) {
                report(Log.ERROR, "SSL error: " + error);
                // Never bypass certificate validation.
                handler.cancel();
            }
        });

        view.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onConsoleMessage(ConsoleMessage message) {
                if (message.messageLevel() == ConsoleMessage.MessageLevel.ERROR
                        || message.messageLevel() == ConsoleMessage.MessageLevel.WARNING) {
                    String line = "JS " + message.messageLevel() + ": " + message.message()
                            + " (" + message.sourceId() + ":" + message.lineNumber() + ")";
                    report(message.messageLevel() == ConsoleMessage.MessageLevel.ERROR
                            ? Log.ERROR : Log.WARN, line);
                }
                return true;
            }
        });

        View decor = activity.getWindow().getDecorView();
        if (!(decor instanceof ViewGroup)) {
            view.destroy();
            throw new IllegalStateException("Window decor is not a ViewGroup");
        }

        // Godot may render through a SurfaceView whose independent Surface is
        // composited above ordinary children of the Activity decor. A normal
        // addView()/bringToFront() cannot move a sibling above that Surface.
        // Use an application-panel child window so Android composites the
        // WebView in a window layer above the game's rendering surface.
        try {
            WindowManager manager = activity.getWindowManager();
            IBinder token = decor.getWindowToken();
            if (token == null) throw new IllegalStateException("Activity decor has no window token yet");
            WindowManager.LayoutParams params = makePanelParams(1, 1, 0, 0, token);
            manager.addView(view, params);
            synchronized (PANEL_WINDOWS) {
                PANEL_WINDOWS.put(view, manager);
                PANEL_PARAMS.put(view, params);
            }
            view.setVisibility(View.VISIBLE);
            report(Log.INFO, "WebView attached as TYPE_APPLICATION_PANEL above Activity content; hardwareAccelerated="
                    + view.isHardwareAccelerated() + ", decor=" + decor.getWidth() + "x" + decor.getHeight());
        } catch (Throwable panelError) {
            report(Log.ERROR, "Application-panel attach failed; falling back to decor child: " + panelError);
            FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(1, 1);
            ((ViewGroup) decor).addView(view, params);
            view.setVisibility(View.VISIBLE);
            view.bringToFront();
            if (Build.VERSION.SDK_INT >= 21) view.setElevation(10000.0f);
        }

        return view;
    }

    public static void setRect(Activity activity, WebView view,
                               int x, int y, int width, int height, boolean visible) {
        if (activity == null || view == null) {
            report(Log.ERROR, "SET_RECT aborted: activity or WebView is null");
            return;
        }
        int request = nextRequest(RECT_REQUESTS, view);
        if (!visible) {
            // Do not hide an active embedded player before its pause command
            // has reached the JavaScript player. The fallback prevents a
            // broken/blocked callback from leaving the overlay visible.
            pausePlayerThen(view, () -> {
                if (isCurrentRequest(RECT_REQUESTS, view, request)) {
                    setRectNow(activity, view, x, y, width, height, false);
                }
            });
            return;
        }
        if (isCurrentRequest(RECT_REQUESTS, view, request)) {
            setRectNow(activity, view, x, y, width, height, true);
        }
    }

    private static void setRectNow(Activity activity, WebView view,
                                   int x, int y, int width, int height, boolean visible) {
        report(Log.INFO, "SET_RECT enter: activity=" + (activity != null)
                + " view=" + (view != null) + " x=" + x + " y=" + y
                + " width=" + width + " height=" + height + " visible=" + visible
                + " thread=" + Thread.currentThread().getName());
        if (activity == null || view == null) {
            report(Log.ERROR, "SET_RECT aborted: activity or WebView is null");
            return;
        }

        final int safeWidth = Math.max(1, width);
        final int safeHeight = Math.max(1, height);
        WindowManager manager;
        WindowManager.LayoutParams params;
        synchronized (PANEL_WINDOWS) {
            manager = PANEL_WINDOWS.get(view);
            params = PANEL_PARAMS.get(view);
        }

        try {
            if (manager != null) {
                View decor = activity.getWindow().getDecorView();
                int[] decorOnScreen = new int[2];
                decor.getLocationOnScreen(decorOnScreen);
                if (params == null) {
                    ViewGroup.LayoutParams current = view.getLayoutParams();
                    if (current instanceof WindowManager.LayoutParams) {
                        params = (WindowManager.LayoutParams) current;
                    } else {
                        params = makePanelParams(safeWidth, safeHeight,
                                decorOnScreen[0] + x, decorOnScreen[1] + y,
                                decor.getWindowToken());
                    }
                    synchronized (PANEL_WINDOWS) { PANEL_PARAMS.put(view, params); }
                }

                params.width = safeWidth;
                params.height = safeHeight;
                params.x = decorOnScreen[0] + x;
                params.y = decorOnScreen[1] + y;
                report(Log.INFO, "SET_RECT panel update: decorOnScreen="
                        + decorOnScreen[0] + "," + decorOnScreen[1]
                        + " params=" + params.width + "x" + params.height
                        + " @" + params.x + "," + params.y
                        + " flags=0x" + Integer.toHexString(params.flags));
                manager.updateViewLayout(view, params);
                view.setVisibility(visible ? View.VISIBLE : View.GONE);
                view.requestLayout();
            } else {
                FrameLayout.LayoutParams childParams =
                        new FrameLayout.LayoutParams(safeWidth, safeHeight);
                childParams.leftMargin = x;
                childParams.topMargin = y;
                view.setLayoutParams(childParams);
                view.setVisibility(visible ? View.VISIBLE : View.GONE);
                if (visible) view.bringToFront();
                if (Build.VERSION.SDK_INT >= 21) view.setElevation(10000.0f);
            }

            report(Log.INFO, "SET_RECT applied: actual=" + view.getWidth() + "x" + view.getHeight()
                    + " visibility=" + view.getVisibility()
                    + " hardwareAccelerated=" + view.isHardwareAccelerated()
                    + " parent=" + (view.getParent() == null ? "null" : view.getParent().getClass().getName()));
            final WindowManager.LayoutParams finalParams = params;
            view.post(() -> report(Log.INFO, "SET_RECT post-layout: actual="
                    + view.getWidth() + "x" + view.getHeight()
                    + " measured=" + view.getMeasuredWidth() + "x" + view.getMeasuredHeight()
                    + " visibility=" + view.getVisibility()
                    + (finalParams == null ? "" : " params=" + finalParams.width + "x" + finalParams.height
                    + " @" + finalParams.x + "," + finalParams.y)));
        } catch (Throwable error) {
            report(Log.ERROR, "SET_RECT FAILED: " + Log.getStackTraceString(error));
        }
    }

    public static void pause(WebView view) {
        if (view == null) return;
        int request = nextRequest(LIFECYCLE_REQUESTS, view);
        pausePlayerThen(view, () -> {
            if (isCurrentRequest(LIFECYCLE_REQUESTS, view, request)) {
                try { view.onPause(); } catch (Throwable error) {
                    report(Log.WARN, "WebView pause failed: " + error);
                }
            }
        });
    }

    private static void pausePlayerThen(WebView view, Runnable afterPause) {
        AtomicBoolean completed = new AtomicBoolean(false);
        Runnable finish = () -> {
            if (completed.compareAndSet(false, true)) afterPause.run();
        };
        try {
            view.evaluateJavascript(
                    "if(window.ytPlayer && ytPlayer.pauseVideo) ytPlayer.pauseVideo();",
                    ignored -> finish.run());
            view.postDelayed(finish, 250);
        } catch (Throwable error) {
            report(Log.WARN, "Could not pause embedded player before lifecycle/visibility change: " + error);
            finish.run();
        }
    }

    public static void resume(WebView view) {
        if (view == null) return;
        nextRequest(LIFECYCLE_REQUESTS, view); // Invalidates any delayed pause callback.
        try { view.onResume(); } catch (Throwable error) {
            report(Log.WARN, "WebView resume failed: " + error);
        }
    }

    public static void remove(Activity activity, WebView view) {
        if (view == null) return;
        Runnable cleanup = () -> removeOnUiThread(view);
        if (Looper.myLooper() == Looper.getMainLooper()) {
            cleanup.run();
        } else if (activity != null) {
            activity.runOnUiThread(cleanup);
        } else {
            view.post(cleanup);
        }
    }

    private static void removeOnUiThread(WebView view) {
        WindowManager manager;
        synchronized (PANEL_WINDOWS) {
            manager = PANEL_WINDOWS.remove(view);
            PANEL_PARAMS.remove(view);
        }
        synchronized (PLAYBACK_REPORTERS) {
            PLAYBACK_REPORTERS.remove(view);
        }
        synchronized (RECT_REQUESTS) { RECT_REQUESTS.remove(view); }
        synchronized (LIFECYCLE_REQUESTS) { LIFECYCLE_REQUESTS.remove(view); }
        try {
            view.removeJavascriptInterface("GodotYouTubeNative");
            if (manager != null) manager.removeViewImmediate(view);
            else ViewParentRemoval.removeFromParent(view);
        } catch (Throwable error) {
            report(Log.WARN, "WebView detach failed: " + error);
        }
        try {
            view.stopLoading();
            view.loadUrl("about:blank");
            view.removeAllViews();
            view.destroy();
        } catch (Throwable error) {
            report(Log.WARN, "WebView destruction failed: " + error);
        }
    }

    public static void loadHtml(WebView view, String html) {
        if (view == null) return;
        synchronized (PLAYBACK_REPORTERS) {
            PlaybackReporter reporter = PLAYBACK_REPORTERS.get(view);
            if (reporter != null) reporter.reset();
        }
        String appOrigin = "https://" + view.getContext().getPackageName();
        String appBaseUrl = appOrigin + "/";
        String preparedHtml = html == null ? "" : html.replace("__GYP_APP_ORIGIN__", appOrigin);
        report(Log.INFO, "Loading HTML into WebView; chars=" + preparedHtml.length()
                + ", appOrigin=" + appOrigin);
        // YouTube requires embedded-player requests to identify the host app.
        // loadDataWithBaseURL supplies the HTTP Referer for the local HTML page.
        view.loadDataWithBaseURL(appBaseUrl, preparedHtml,
                "text/html", "UTF-8", null);
    }

    public static void evaluate(WebView view, String script) {
        if (view == null) return;
        view.evaluateJavascript(script, null);
    }

    public static String getPlaybackSnapshot(WebView view) {
        if (view == null) return EMPTY_PLAYBACK_SNAPSHOT;
        synchronized (PLAYBACK_REPORTERS) {
            PlaybackReporter reporter = PLAYBACK_REPORTERS.get(view);
            return reporter == null ? EMPTY_PLAYBACK_SNAPSHOT : reporter.getSnapshot();
        }
    }

    private static final class ViewParentRemoval {
        static void removeFromParent(View view) {
            if (view.getParent() instanceof ViewGroup) {
                ((ViewGroup) view.getParent()).removeView(view);
            }
        }
    }
}
