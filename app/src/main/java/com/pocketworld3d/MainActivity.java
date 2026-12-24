package com.pocketworld3d;

import android.app.Activity;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.graphics.Color;
import android.view.Gravity;

public final class MainActivity extends Activity {
    private WorldView world;
    private float lastX, lastY;
    private boolean dragging;
    private int touchMode = 1;

    static {
        System.loadLibrary("pocketworld");
    }

    private static native void nativeInit();
    private static native void nativeResize(int width, int height);
    private static native void nativeRender(float deltaSeconds);
    private static native void nativeTouch(float deltaX, float deltaY, int action);

    @Override public void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().getDecorView().setSystemUiVisibility(
            View.SYSTEM_UI_FLAG_FULLSCREEN |
            View.SYSTEM_UI_FLAG_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_IMMERSIVE_STICKY |
            View.SYSTEM_UI_FLAG_LAYOUT_STABLE |
            View.SYSTEM_UI_FLAG_LAYOUT_HIDE_NAVIGATION |
            View.SYSTEM_UI_FLAG_LAYOUT_FULLSCREEN
        );

        FrameLayout root = new FrameLayout(this);
        world = new WorldView();
        root.addView(world, new FrameLayout.LayoutParams(-1, -1));

        TextView title = new TextView(this);
        title.setText("POCKET WORLD  /  FIELD TEST");
        title.setTextColor(Color.WHITE);
        title.setTextSize(11);
        title.setLetterSpacing(0.16f);
        title.setShadowLayer(5f, 0f, 2f, Color.BLACK);
        FrameLayout.LayoutParams label = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.START);
        label.setMargins(24, 18, 0, 0);
        root.addView(title, label);

        TextView hint = new TextView(this);
        hint.setText("اليسار: حركة اللاعب     |     اليمين: تحريك الكاميرا");
        hint.setTextColor(0xFFE8F0E9);
        hint.setTextSize(12);
        hint.setShadowLayer(5f, 0f, 2f, Color.BLACK);
        FrameLayout.LayoutParams hintBox = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        hintBox.bottomMargin = 18;
        root.addView(hint, hintBox);
        setContentView(root);

        world.setOnTouchListener((v, event) -> {
            float x = event.getX() / Math.max(1f, v.getWidth());
            float y = event.getY() / Math.max(1f, v.getHeight());
            if (event.getAction() == MotionEvent.ACTION_DOWN) {
                lastX = x; lastY = y; dragging = true;
                touchMode = event.getX() < v.getWidth() * 0.48f ? 1 : 2;
                nativeTouch(0f, 0f, 0);
                return true;
            }
            if (event.getAction() == MotionEvent.ACTION_MOVE && dragging) {
                nativeTouch(x - lastX, y - lastY, touchMode);
                lastX = x; lastY = y;
                return true;
            }
            if (event.getAction() == MotionEvent.ACTION_UP || event.getAction() == MotionEvent.ACTION_CANCEL) {
                dragging = false;
                nativeTouch(0f, 0f, 2);
                return true;
            }
            return true;
        });
    }

    @Override protected void onResume() { super.onResume(); if (world != null) world.onResume(); }
    @Override protected void onPause() { if (world != null) world.onPause(); super.onPause(); }

    private final class WorldView extends GLSurfaceView implements GLSurfaceView.Renderer {
        private long previousFrame;
        WorldView() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setPreserveEGLContextOnPause(true);
            setRenderer(this);
            setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        }
        @Override public void onSurfaceCreated(javax.microedition.khronos.opengles.GL10 gl, javax.microedition.khronos.egl.EGLConfig config) {
            nativeInit();
            previousFrame = System.nanoTime();
        }
        @Override public void onSurfaceChanged(javax.microedition.khronos.opengles.GL10 gl, javax.microedition.khronos.egl.EGLConfig config, int width, int height) {
            nativeResize(width, height);
        }
        @Override public void onDrawFrame(javax.microedition.khronos.opengles.GL10 gl) {
            long now = System.nanoTime();
            float dt = Math.min(0.05f, (now - previousFrame) / 1_000_000_000f);
            previousFrame = now;
            nativeRender(dt);
        }
    }
}
