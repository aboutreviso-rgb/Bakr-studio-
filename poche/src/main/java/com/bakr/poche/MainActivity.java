package com.bakr.poche;

import android.Manifest;
import android.app.Activity;
import android.content.ContentValues;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Environment;
import android.provider.MediaStore;
import android.util.Base64;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.PermissionRequest;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;

import androidx.webkit.WebViewAssetLoader;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/** BAKR Poche : accordeur, métronome, gammes et mémos vocaux. L'interface est dans assets/index.html. */
public class MainActivity extends Activity {

    private static final int REQ_MIC = 1;

    private WebView web;
    private PermissionRequest pendingPermission;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        // l'écran reste allumé (métronome, accordeur)
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        web = new WebView(this);
        setContentView(web);

        WebSettings s = web.getSettings();
        s.setJavaScriptEnabled(true);
        s.setDomStorageEnabled(true);
        s.setDatabaseEnabled(true);
        s.setMediaPlaybackRequiresUserGesture(false);
        s.setAllowFileAccess(false);
        s.setAllowContentAccess(false);

        // Sert les fichiers de /assets sur une origine https sécurisée (nécessaire pour le micro)
        final WebViewAssetLoader loader = new WebViewAssetLoader.Builder()
                .addPathHandler("/assets/", new WebViewAssetLoader.AssetsPathHandler(this))
                .build();

        web.setWebViewClient(new WebViewClient() {
            @Override
            public WebResourceResponse shouldInterceptRequest(WebView view, WebResourceRequest request) {
                return loader.shouldInterceptRequest(request.getUrl());
            }
        });

        web.setWebChromeClient(new WebChromeClient() {
            @Override
            public void onPermissionRequest(final PermissionRequest request) {
                runOnUiThread(() -> {
                    if (checkSelfPermission(Manifest.permission.RECORD_AUDIO) == PackageManager.PERMISSION_GRANTED) {
                        request.grant(request.getResources());
                    } else {
                        pendingPermission = request;
                        requestPermissions(new String[]{Manifest.permission.RECORD_AUDIO}, REQ_MIC);
                    }
                });
            }
        });

        web.addJavascriptInterface(new Bridge(), "AndroidBridge");
        web.loadUrl("https://appassets.androidplatform.net/assets/index.html");
    }

    @Override
    public void onRequestPermissionsResult(int requestCode, String[] permissions, int[] grantResults) {
        super.onRequestPermissionsResult(requestCode, permissions, grantResults);
        if (requestCode == REQ_MIC && pendingPermission != null) {
            if (grantResults.length > 0 && grantResults[0] == PackageManager.PERMISSION_GRANTED) {
                pendingPermission.grant(pendingPermission.getResources());
            } else {
                pendingPermission.deny();
            }
            pendingPermission = null;
        }
    }

    /** Pont JavaScript : reçoit un WAV par morceaux et l'enregistre dans Musique/BAKR Poche */
    private class Bridge {
        private String name;
        private File tmp;
        private OutputStream out;

        @JavascriptInterface
        public void beginFile(String fileName) {
            try {
                name = fileName;
                tmp = new File(getCacheDir(), "export.tmp");
                out = new FileOutputStream(tmp);
            } catch (Exception e) {
                out = null;
            }
        }

        @JavascriptInterface
        public void appendChunk(String b64) {
            if (out == null) return;
            try {
                out.write(Base64.decode(b64, Base64.DEFAULT));
            } catch (Exception ignored) {
            }
        }

        @JavascriptInterface
        public String endFile() {
            if (out == null) return "";
            try {
                out.close();
                out = null;
                if (Build.VERSION.SDK_INT >= 29) {
                    ContentValues v = new ContentValues();
                    v.put(MediaStore.MediaColumns.DISPLAY_NAME, name);
                    v.put(MediaStore.MediaColumns.MIME_TYPE, "audio/wav");
                    v.put(MediaStore.MediaColumns.RELATIVE_PATH, Environment.DIRECTORY_MUSIC + "/BAKR Poche");
                    v.put(MediaStore.MediaColumns.IS_PENDING, 1);
                    Uri uri = getContentResolver().insert(MediaStore.Audio.Media.EXTERNAL_CONTENT_URI, v);
                    if (uri == null) return "";
                    try (InputStream in = new FileInputStream(tmp); OutputStream os = getContentResolver().openOutputStream(uri)) {
                        copy(in, os);
                    }
                    ContentValues done = new ContentValues();
                    done.put(MediaStore.MediaColumns.IS_PENDING, 0);
                    getContentResolver().update(uri, done, null, null);
                    tmp.delete();
                    return "Musique/BAKR Poche/" + name;
                } else {
                    File dir = new File(getExternalFilesDir(Environment.DIRECTORY_MUSIC), "BAKR Poche");
                    if (!dir.exists()) dir.mkdirs();
                    File dest = new File(dir, name);
                    try (InputStream in = new FileInputStream(tmp); OutputStream os = new FileOutputStream(dest)) {
                        copy(in, os);
                    }
                    tmp.delete();
                    return dest.getAbsolutePath();
                }
            } catch (Exception e) {
                return "";
            }
        }

        private void copy(InputStream in, OutputStream os) throws java.io.IOException {
            byte[] buf = new byte[65536];
            int n;
            while ((n = in.read(buf)) > 0) os.write(buf, 0, n);
        }
    }
}
