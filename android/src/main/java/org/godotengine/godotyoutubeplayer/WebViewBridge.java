package org.godotengine.godotyoutubeplayer;

import android.app.Activity;
import android.os.Build;
import android.os.Process;
import android.util.Log;
import android.view.View;
import android.view.ViewGroup;
import android.webkit.ConsoleMessage;
import android.webkit.SslErrorHandler;
import android.net.http.SslError;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import java.util.ArrayList;

/**
 * Source-level Android bridge. Compiled directly into the host APK; no AAR.
 * Diagnostic build: WebView navigation, HTTP, SSL and JavaScript-console
 * messages are queued for the GDExtension and also written to Logcat.
 */
public final class WebViewBridge {
    private static final String TAG = "GodotYouTubePlayer";
    private static boolean dataDirectoryConfigured = false;
    private static final ArrayList<String> diagnosticQueue = new ArrayList<>();

    private static void report(String message) {
        Log.i(TAG, message);
        synchronized (diagnosticQueue) {
            diagnosticQueue.add(message);
            // Keep the queue bounded if Godot is temporarily not polling.
            while (diagnosticQueue.size() > 100) diagnosticQueue.remove(0);
        }
    }

    /** Called by the GDExtension to forward Java-side events into Godot. */
    public static String drainDiagnostics() {
        synchronized (diagnosticQueue) {
            if (diagnosticQueue.isEmpty()) return "";
            StringBuilder result = new StringBuilder();
            for (String item : diagnosticQueue) {
                if (result.length() > 0) result.append("\n");
                result.append(item.replace("\n", " "));
            }
            diagnosticQueue.clear();
            return result.toString();
        }
    }

    private WebViewBridge() {}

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

        report("Java: Creating WebView. SDK=" + Build.VERSION.SDK_INT + ", pid=" + Process.myPid());
        WebView view = new WebView(activity);
        WebSettings settings = view.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setMediaPlaybackRequiresUserGesture(true);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        settings.setJavaScriptCanOpenWindowsAutomatically(false);
        settings.setSupportMultipleWindows(false);
        view.setBackgroundColor(0xFF000000);
        view.setFocusable(true);
        view.setFocusableInTouchMode(true);

        view.setWebViewClient(new WebViewClient() {
            @Override
            public void onPageStarted(WebView webView, String url, android.graphics.Bitmap favicon) {
                report("WebView: Page started: " + url);
            }

            @Override
            public void onPageFinished(WebView webView, String url) {
                report("WebView: Page finished: " + url);
            }

            @Override
            public void onReceivedError(WebView webView, WebResourceRequest request, WebResourceError error) {
                if (request != null && request.isForMainFrame()) {
                    report("ERROR: Main-frame load error: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                } else if (request != null) {
                    report("WebView resource warning: " + request.getUrl() + " code=" + error.getErrorCode()
                            + " description=" + error.getDescription());
                }
            }

            @Override
            public void onReceivedHttpError(WebView webView, WebResourceRequest request,
                                            android.webkit.WebResourceResponse response) {
                report("HTTP ERROR " + response.getStatusCode() + " for " + request.getUrl());
            }

            @Override
            public void onReceivedSslError(WebView webView, SslErrorHandler handler, SslError error) {
                report("SSL ERROR: " + error);
                // Never bypass certificate validation.
                handler.cancel();
            }
        });

        view.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onConsoleMessage(ConsoleMessage message) {
                String line = "JS " + message.messageLevel() + ": " + message.message()
                        + " (" + message.sourceId() + ":" + message.lineNumber() + ")";
                report(line);
                return true;
            }
        });

        View decor = activity.getWindow().getDecorView();
        if (!(decor instanceof ViewGroup)) {
            view.destroy();
            throw new IllegalStateException("Window decor is not a ViewGroup");
        }
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(1, 1);
        ((ViewGroup) decor).addView(view, params);
        view.setVisibility(View.VISIBLE);
        report("Java: WebView attached to activity decor view");
        return view;
    }

    public static void setRect(Activity activity, WebView view,
                               int x, int y, int width, int height, boolean visible) {
        if (activity == null || view == null) return;
        FrameLayout.LayoutParams params = new FrameLayout.LayoutParams(
                Math.max(1, width), Math.max(1, height));
        view.setLayoutParams(params);
        view.setX(x);
        view.setY(y);
        view.setVisibility(visible ? View.VISIBLE : View.GONE);
        report("Java: WebView rect x=" + x + " y=" + y + " w=" + width + " h=" + height
                + " visible=" + visible);
    }

    public static void remove(Activity activity, WebView view) {
        if (view == null) return;
        report("Java: Removing WebView");
        ViewParentRemoval.removeFromParent(view);
        view.stopLoading();
        view.loadUrl("about:blank");
        view.removeAllViews();
        view.destroy();
    }

    public static void loadHtml(WebView view, String html) {
        if (view == null) return;
        report("Java: Loading HTML into WebView; chars=" + (html == null ? 0 : html.length()));
        view.loadDataWithBaseURL("https://www.youtube.com", html,
                "text/html", "UTF-8", null);
    }

    public static void evaluate(WebView view, String script) {
        if (view == null) return;
        report("Java: evaluateJavascript requested");
        view.evaluateJavascript(script, null);
    }

    private static final class ViewParentRemoval {
        static void removeFromParent(View view) {
            if (view.getParent() instanceof ViewGroup) {
                ((ViewGroup) view.getParent()).removeView(view);
            }
        }
    }
}
