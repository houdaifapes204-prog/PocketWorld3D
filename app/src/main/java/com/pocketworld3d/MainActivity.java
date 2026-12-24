package com.pocketworld3d;

import android.app.Activity;
import android.content.res.AssetManager;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.MotionEvent;
import android.view.View;
import android.widget.FrameLayout;
import android.widget.TextView;
import android.graphics.Color;
import android.view.Gravity;
import android.util.SparseArray;
import android.util.SparseIntArray;

public final class MainActivity extends Activity {
    private WorldView world;
    private final SparseArray<float[]> lastTouch = new SparseArray<>();
    private final SparseIntArray touchModes = new SparseIntArray();

    static {
        System.loadLibrary("pocketworld");
    }

    private static native void nativeInit(AssetManager assets);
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

        TextView jump = new TextView(this);
        jump.setText("قفز");
        jump.setTextColor(Color.WHITE);
        jump.setTextSize(16);
        jump.setGravity(Gravity.CENTER);
        jump.setBackgroundColor(0x88405862);
        FrameLayout.LayoutParams jumpBox = new FrameLayout.LayoutParams(112, 68, Gravity.BOTTOM | Gravity.END);
        jumpBox.setMargins(0, 0, 24, 58);
        root.addView(jump, jumpBox);
        jump.setOnClickListener(view -> nativeTouch(0f, 0f, 3));
        setContentView(root);

        world.setOnTouchListener((v, event) -> {
            final int action = event.getActionMasked();
            final int index = event.getActionIndex();

            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                final int pointerId = event.getPointerId(index);
                final float x = event.getX(index) / Math.max(1f, v.getWidth());
                final float y = event.getY(index) / Math.max(1f, v.getHeight());
                lastTouch.put(pointerId, new float[]{x, y});
                touchModes.put(pointerId, event.getX(index) < v.getWidth() * 0.48f ? 1 : 2);
                return true;
            }

            if (action == MotionEvent.ACTION_MOVE) {
                for (int i = 0; i < event.getPointerCount(); i++) {
                    final int pointerId = event.getPointerId(i);
                    final float[] previous = lastTouch.get(pointerId);
                    if (previous == null) continue;
                    final float x = event.getX(i) / Math.max(1f, v.getWidth());
                    final float y = event.getY(i) / Math.max(1f, v.getHeight());
                    nativeTouch(x - previous[0], y - previous[1], touchModes.get(pointerId, 1));
                    previous[0] = x;
                    previous[1] = y;
                }
                return true;
            }

            if (action == MotionEvent.ACTION_POINTER_UP) {
                final int pointerId = event.getPointerId(index);
                lastTouch.remove(pointerId);
                touchModes.delete(pointerId);
                return true;
            }

            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                lastTouch.clear();
                touchModes.clear();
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
            nativeInit(MainActivity.this.getAssets());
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
