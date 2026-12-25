package org.example.aurora;

import android.app.PictureInPictureParams;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.util.Rational;
import android.view.WindowInsets;
import android.view.WindowInsetsController;
import android.view.WindowManager;
import org.qtproject.qt.android.bindings.QtActivity;

public class AuroraActivity extends QtActivity {
    public static final int REQ_OPEN_DOCUMENT = 6501;
    public static final int REQ_OPEN_DOCUMENT_TREE = 6502;

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.P) {
            WindowManager.LayoutParams lp = getWindow().getAttributes();
            lp.layoutInDisplayCutoutMode =
                WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
            getWindow().setAttributes(lp);
        }
        handleIncomingIntent(getIntent());
    }

    @Override
    protected void onNewIntent(Intent intent) {
        super.onNewIntent(intent);
        setIntent(intent);
        handleIncomingIntent(intent);
    }

    private void handleIncomingIntent(Intent intent) {
        if (intent == null) {
            return;
        }
        String action = intent.getAction();
        Uri target = null;
        if (Intent.ACTION_VIEW.equals(action)) {
            target = intent.getData();
        } else if (Intent.ACTION_SEND.equals(action)) {
            target = intent.getParcelableExtra(Intent.EXTRA_STREAM);
        } else {
            return;
        }
        if (target == null) {
            Log.w("AuroraActivity", "Rejected incoming intent with missing URI");
            return;
        }
        String raw = target.toString();
        String scheme = target.getScheme();
        if (scheme == null || (!"content".equalsIgnoreCase(scheme) && !"file".equalsIgnoreCase(scheme)) ||
            raw.length() > 4096 || raw.contains("..") || raw.indexOf('\n') >= 0 || raw.indexOf('\r') >= 0) {
            Log.w("AuroraActivity", "Rejected untrusted/malformed incoming URI");
            return;
        }
        Log.i("AuroraActivity", "Accepted incoming media intent (" + action + ")");
    }

    public void setImmersiveFullscreen(final boolean enabled) {
        runOnUiThread(() -> {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.R) {
                WindowInsetsController controller = getWindow().getInsetsController();
                if (controller != null) {
                    if (enabled) {
                        controller.hide(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                        controller.setSystemBarsBehavior(
                            WindowInsetsController.BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE);
                    } else {
                        controller.show(WindowInsets.Type.statusBars() | WindowInsets.Type.navigationBars());
                    }
                }
            }
        });
    }

    public void launchSafPicker(boolean treeMode) {
        Intent intent = new Intent(treeMode ? Intent.ACTION_OPEN_DOCUMENT_TREE : Intent.ACTION_OPEN_DOCUMENT);
        if (!treeMode) {
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            intent.putExtra(Intent.EXTRA_MIME_TYPES, new String[] {"video/*", "audio/*"});
        }
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_PERSISTABLE_URI_PERMISSION);
        startActivityForResult(intent, treeMode ? REQ_OPEN_DOCUMENT_TREE : REQ_OPEN_DOCUMENT);
    }

    public boolean tryEnterPip(int aspectNum, int aspectDen) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
            return false;
        }
        if (!getPackageManager().hasSystemFeature(PackageManager.FEATURE_PICTURE_IN_PICTURE)) {
            return false;
        }
        PictureInPictureParams.Builder builder = new PictureInPictureParams.Builder();
        if (aspectNum > 0 && aspectDen > 0) {
            builder.setAspectRatio(new Rational(aspectNum, aspectDen));
        }
        return enterPictureInPictureMode(builder.build());
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (resultCode == RESULT_OK && data != null &&
            (requestCode == REQ_OPEN_DOCUMENT || requestCode == REQ_OPEN_DOCUMENT_TREE)) {
            Uri uri = data.getData();
            if (uri != null) {
                try {
                    getContentResolver().takePersistableUriPermission(
                        uri, Intent.FLAG_GRANT_READ_URI_PERMISSION);
                } catch (SecurityException ignored) {
                    // Transient grant remains usable for the current session.
                }
            }
        }
    }
}
