package com.pocketworld3d;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.res.AssetManager;
import android.graphics.Canvas;
import android.graphics.Color;
import android.graphics.Paint;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.util.SparseArray;
import android.view.Gravity;
import android.view.MotionEvent;
import android.view.View;
import android.view.ViewGroup;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

public final class MainActivity extends Activity {
    private WorldView world;
    private FrameLayout root;
    private FrameLayout menuOverlay;
    private FrameLayout gameControls;
    private JoystickView joystick;
    private final SparseArray<float[]> cameraTouches = new SparseArray<>();
    private boolean highQuality = false;
    private boolean gameStarted = false;

    static {
        System.loadLibrary("pocketworld");
    }

    private static native void nativeInit(AssetManager assets);
    private static native void nativeResize(int width, int height);
    private static native void nativeRender(float deltaSeconds);
    private static native void nativeTouch(float x, float y, int action);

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

        root = new FrameLayout(this);
        world = new WorldView();
        root.addView(world, new FrameLayout.LayoutParams(-1, -1));

        buildGameControls();
        menuOverlay = new FrameLayout(this);
        root.addView(menuOverlay, new FrameLayout.LayoutParams(-1, -1));
        setContentView(root);

        showMenu(false);
    }

    private void buildGameControls() {
        gameControls = new FrameLayout(this);
        gameControls.setVisibility(View.GONE);
        root.addView(gameControls, new FrameLayout.LayoutParams(-1, -1));

        TextView logo = new TextView(this);
        logo.setText("RIVERBOUND   /   GREENHAVEN");
        logo.setTextColor(0xFFF2F4E9);
        logo.setTextSize(11);
        logo.setLetterSpacing(.14f);
        logo.setTypeface(Typeface.create("sans-serif-condensed", Typeface.BOLD));
        logo.setShadowLayer(5f, 0f, 2f, Color.BLACK);
        FrameLayout.LayoutParams logoBox = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.START);
        logoBox.setMargins(dp(22), dp(18), 0, 0);
        gameControls.addView(logo, logoBox);

        TextView zone = new TextView(this);
        zone.setText("THE RIVER VALLEY  •  DAY 01");
        zone.setTextColor(0xFFD5DFC8);
        zone.setTextSize(9);
        zone.setLetterSpacing(.10f);
        zone.setShadowLayer(4f, 0f, 1f, Color.BLACK);
        FrameLayout.LayoutParams zoneBox = new FrameLayout.LayoutParams(-2, -2, Gravity.TOP | Gravity.START);
        zoneBox.setMargins(dp(22), dp(39), 0, 0);
        gameControls.addView(zone, zoneBox);

        TextView pause = actionButton("Ⅱ", 48, 0xB51B2924);
        FrameLayout.LayoutParams pauseBox = new FrameLayout.LayoutParams(dp(48), dp(48), Gravity.TOP | Gravity.END);
        pauseBox.setMargins(0, dp(14), dp(18), 0);
        gameControls.addView(pause, pauseBox);
        pause.setOnClickListener(v -> showMenu(true));

        joystick = new JoystickView();
        FrameLayout.LayoutParams stickBox = new FrameLayout.LayoutParams(dp(164), dp(164), Gravity.BOTTOM | Gravity.START);
        stickBox.setMargins(dp(22), 0, 0, dp(24));
        gameControls.addView(joystick, stickBox);

        TextView cameraHint = new TextView(this);
        cameraHint.setText("اسحب يمين الشاشة لتحريك الكاميرا");
        cameraHint.setTextColor(0xDDEAF1E5);
        cameraHint.setTextSize(10);
        cameraHint.setShadowLayer(4f, 0f, 1f, Color.BLACK);
        FrameLayout.LayoutParams cameraHintBox = new FrameLayout.LayoutParams(-2, -2, Gravity.BOTTOM | Gravity.CENTER_HORIZONTAL);
        cameraHintBox.bottomMargin = dp(20);
        gameControls.addView(cameraHint, cameraHintBox);

        LinearLayout actions = new LinearLayout(this);
        actions.setOrientation(LinearLayout.HORIZONTAL);
        actions.setGravity(Gravity.CENTER_VERTICAL);
        FrameLayout.LayoutParams actionsBox = new FrameLayout.LayoutParams(-2, dp(94), Gravity.BOTTOM | Gravity.END);
        actionsBox.setMargins(0, 0, dp(20), dp(22));
        gameControls.addView(actions, actionsBox);

        TextView sprint = actionButton("ركض", 70, 0xB5274938);
        LinearLayout.LayoutParams sprintBox = new LinearLayout.LayoutParams(dp(70), dp(70));
        sprintBox.setMargins(0, 0, dp(12), 0);
        actions.addView(sprint, sprintBox);
        sprint.setOnTouchListener((v, event) -> {
            int action = event.getActionMasked();
            if (action == MotionEvent.ACTION_DOWN) {
                nativeTouch(0f, 0f, 6);
                sprint.setAlpha(.75f);
                return true;
            }
            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                nativeTouch(0f, 0f, 7);
                sprint.setAlpha(1f);
                return true;
            }
            return true;
        });

        TextView jump = actionButton("قفز", 82, 0xD1C69A58);
        LinearLayout.LayoutParams jumpBox = new LinearLayout.LayoutParams(dp(82), dp(82));
        actions.addView(jump, jumpBox);
        jump.setOnClickListener(v -> nativeTouch(0f, 0f, 3));

        world.setOnTouchListener((view, event) -> {
            final int action = event.getActionMasked();
            final int index = event.getActionIndex();

            if (action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN) {
                final float px = event.getX(index);
                if (px >= view.getWidth() * .40f) {
                    int pointerId = event.getPointerId(index);
                    cameraTouches.put(pointerId, new float[]{
                        px / Math.max(1f, view.getWidth()),
                        event.getY(index) / Math.max(1f, view.getHeight())
                    });
                }
                return true;
            }

            if (action == MotionEvent.ACTION_MOVE) {
                for (int i = 0; i < event.getPointerCount(); i++) {
                    int pointerId = event.getPointerId(i);
                    float[] previous = cameraTouches.get(pointerId);
                    if (previous == null) continue;
                    float x = event.getX(i) / Math.max(1f, view.getWidth());
                    float y = event.getY(i) / Math.max(1f, view.getHeight());
                    nativeTouch(x - previous[0], y - previous[1], 2);
                    previous[0] = x;
                    previous[1] = y;
                }
                return true;
            }

            if (action == MotionEvent.ACTION_POINTER_UP) {
                cameraTouches.remove(event.getPointerId(index));
                return true;
            }

            if (action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_CANCEL) {
                cameraTouches.clear();
                return true;
            }
            return true;
        });
    }

    private void showMenu(boolean paused) {
        nativeTouch(0f, 0f, 5);
        nativeTouch(0f, 0f, 7);
        gameControls.setVisibility(View.GONE);
        cameraTouches.clear();

        menuOverlay.removeAllViews();
        menuOverlay.setVisibility(View.VISIBLE);
        GradientDrawable backdrop = new GradientDrawable(
            GradientDrawable.Orientation.TL_BR,
            new int[]{0xF20B1714, 0xE21D332B, 0xF20D1916}
        );
        menuOverlay.setBackground(backdrop);

        LinearLayout panel = new LinearLayout(this);
        panel.setOrientation(LinearLayout.VERTICAL);
        panel.setGravity(Gravity.CENTER_HORIZONTAL);
        panel.setPadding(dp(28), dp(26), dp(28), dp(24));
        GradientDrawable panelBg = new GradientDrawable();
        panelBg.setColor(0xE91A2A24);
        panelBg.setCornerRadius(dp(22));
        panelBg.setStroke(dp(1), 0x667C9A79);
        panel.setBackground(panelBg);
        panel.setElevation(dp(16));
        FrameLayout.LayoutParams panelBox = new FrameLayout.LayoutParams(dp(326), -2, Gravity.CENTER);
        panelBox.setMargins(dp(20), dp(20), dp(20), dp(20));
        menuOverlay.addView(panel, panelBox);

        TextView eyebrow = new TextView(this);
        eyebrow.setText("AN OPEN WORLD ADVENTURE");
        eyebrow.setTextColor(0xFFB9C89D);
        eyebrow.setTextSize(9);
        eyebrow.setLetterSpacing(.24f);
        eyebrow.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        panel.addView(eyebrow, centeredWrap());

        TextView title = new TextView(this);
        title.setText("RIVERBOUND");
        title.setTextColor(0xFFF0EBD6);
        title.setTextSize(37);
        title.setLetterSpacing(.12f);
        title.setGravity(Gravity.CENTER);
        title.setTypeface(Typeface.create("serif", Typeface.BOLD));
        LinearLayout.LayoutParams titleBox = centeredWrap();
        titleBox.topMargin = dp(7);
        panel.addView(title, titleBox);

        TextView subtitle = new TextView(this);
        subtitle.setText("GREENHAVEN  •  THE FIRST JOURNEY");
        subtitle.setTextColor(0xFFD4B77A);
        subtitle.setTextSize(9);
        subtitle.setLetterSpacing(.13f);
        LinearLayout.LayoutParams subtitleBox = centeredWrap();
        subtitleBox.topMargin = dp(3);
        panel.addView(subtitle, subtitleBox);

        View divider = new View(this);
        divider.setBackgroundColor(0x557E9A76);
        LinearLayout.LayoutParams dividerBox = new LinearLayout.LayoutParams(dp(190), dp(1));
        dividerBox.topMargin = dp(18);
        dividerBox.bottomMargin = dp(16);
        panel.addView(divider, dividerBox);

        TextView description = new TextView(this);
        description.setText(paused ? "توقفت الرحلة مؤقتاً" : "عالم أخضر ينتظرك… ابدأ رحلتك على ضفاف النهر");
        description.setTextColor(0xFFE0E7D9);
        description.setTextSize(13);
        description.setGravity(Gravity.CENTER);
        description.setLineSpacing(dp(3), 1f);
        LinearLayout.LayoutParams descBox = centeredWrap();
        descBox.bottomMargin = dp(17);
        panel.addView(description, descBox);

        TextView primary = menuButton(paused ? "متابعة اللعب" : "ابدأ الرحلة", 0xFFB9C98E, 0xFF17231D);
        panel.addView(primary, buttonBox());
        primary.setOnClickListener(v -> {
            gameStarted = true;
            menuOverlay.setVisibility(View.GONE);
            gameControls.setVisibility(View.VISIBLE);
            if (joystick != null) joystick.resetStick();
        });

        TextView secondary = menuButton(paused ? "إعادة من البداية" : "طريقة اللعب", 0xFF31473A, 0xFFF0EBD6);
        LinearLayout.LayoutParams secondaryBox = buttonBox();
        secondaryBox.topMargin = dp(9);
        panel.addView(secondary, secondaryBox);
        secondary.setOnClickListener(v -> {
            if (paused) {
                nativeTouch(0f, 0f, 9);
                gameControls.setVisibility(View.VISIBLE);
                menuOverlay.setVisibility(View.GONE);
            } else {
                new AlertDialog.Builder(this)
                    .setTitle("طريقة اللعب")
                    .setMessage("• حرّك الجويستيك أسفل اليسار للمشي.\n• اسحب في الجهة اليمنى لتدوير الكاميرا والشخصية.\n• زر ركض يزيد السرعة.\n• زر قفز للقفز فوق العوائق.")
                    .setPositiveButton("فهمت", (dialog, which) -> dialog.dismiss())
                    .show();
            }
        });

        TextView quality = menuButton("جودة الرسومات: " + (highQuality ? "عالية" : "متوازنة"), 0x223C5545, 0xFFDDE7D8);
        LinearLayout.LayoutParams qualityBox = buttonBox();
        qualityBox.topMargin = dp(9);
        panel.addView(quality, qualityBox);
        quality.setOnClickListener(v -> {
            highQuality = !highQuality;
            nativeTouch(highQuality ? 1f : 0f, 0f, 8);
            quality.setText("جودة الرسومات: " + (highQuality ? "عالية" : "متوازنة"));
        });

        TextView footer = new TextView(this);
        footer.setText("BUILT FOR THE JOURNEY  •  v0.2");
        footer.setTextColor(0xFF879A83);
        footer.setTextSize(8);
        footer.setLetterSpacing(.15f);
        LinearLayout.LayoutParams footerBox = centeredWrap();
        footerBox.topMargin = dp(16);
        panel.addView(footer, footerBox);

        if (paused) {
            TextView back = menuButton("القائمة الرئيسية", 0x222F4034, 0xFFB9C9B7);
            LinearLayout.LayoutParams backBox = buttonBox();
            backBox.topMargin = dp(8);
            panel.addView(back, backBox);
            back.setOnClickListener(v -> {
                nativeTouch(0f, 0f, 9);
                showMenu(false);
            });
        }
    }

    private LinearLayout.LayoutParams centeredWrap() {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-2, -2);
        p.gravity = Gravity.CENTER_HORIZONTAL;
        return p;
    }

    private LinearLayout.LayoutParams buttonBox() {
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, dp(48));
        return p;
    }

    private TextView menuButton(String label, int background, int foreground) {
        TextView button = new TextView(this);
        button.setText(label);
        button.setTextSize(13);
        button.setGravity(Gravity.CENTER);
        button.setTextColor(foreground);
        button.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        GradientDrawable shape = new GradientDrawable();
        shape.setColor(background);
        shape.setCornerRadius(dp(13));
        shape.setStroke(dp(1), 0x337A9878);
        button.setBackground(shape);
        button.setClickable(true);
        return button;
    }

    private TextView actionButton(String label, int sizeDp, int background) {
        TextView button = new TextView(this);
        button.setText(label);
        button.setTextColor(0xFFF5F2E6);
        button.setTextSize(label.length() > 2 ? 12 : 17);
        button.setGravity(Gravity.CENTER);
        button.setTypeface(Typeface.create("sans-serif", Typeface.BOLD));
        GradientDrawable shape = new GradientDrawable();
        shape.setShape(GradientDrawable.OVAL);
        shape.setColor(background);
        shape.setStroke(dp(1), 0x887E9978);
        button.setBackground(shape);
        button.setElevation(dp(5));
        button.setClickable(true);
        return button;
    }

    private int dp(float value) {
        return Math.round(value * getResources().getDisplayMetrics().density);
    }

    @Override protected void onResume() {
        super.onResume();
        if (world != null) world.onResume();
    }

    @Override protected void onPause() {
        nativeTouch(0f, 0f, 5);
        nativeTouch(0f, 0f, 7);
        if (joystick != null) joystick.resetStick();
        if (world != null) world.onPause();
        super.onPause();
    }

    private final class JoystickView extends View {
        private final Paint paint = new Paint(Paint.ANTI_ALIAS_FLAG);
        private float centerX, centerY, radius, knobX, knobY;
        private float axisX, axisY;
        private int activePointer = -1;

        JoystickView() {
            super(MainActivity.this);
            setLayerType(View.LAYER_TYPE_SOFTWARE, null);
        }

        @Override protected void onSizeChanged(int w, int h, int oldw, int oldh) {
            centerX = w * .5f;
            centerY = h * .5f;
            radius = Math.min(w, h) * .37f;
            knobX = centerX;
            knobY = centerY;
        }

        @Override protected void onDraw(Canvas canvas) {
            super.onDraw(canvas);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0x55202E27);
            canvas.drawCircle(centerX, centerY, radius * 1.27f, paint);
            paint.setColor(0xA92D4338);
            canvas.drawCircle(centerX, centerY, radius, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dp(1.5f));
            paint.setColor(0xAAAFBE98);
            canvas.drawCircle(centerX, centerY, radius, paint);
            paint.setStrokeWidth(dp(1));
            paint.setColor(0x557F9A78);
            canvas.drawLine(centerX - radius * .55f, centerY, centerX + radius * .55f, centerY, paint);
            canvas.drawLine(centerX, centerY - radius * .55f, centerX, centerY + radius * .55f, paint);
            paint.setStyle(Paint.Style.FILL);
            paint.setColor(0xD8C5D1AC);
            canvas.drawCircle(knobX, knobY, radius * .43f, paint);
            paint.setStyle(Paint.Style.STROKE);
            paint.setStrokeWidth(dp(2));
            paint.setColor(0xFFE5E9D6);
            canvas.drawCircle(knobX, knobY, radius * .43f, paint);
            paint.setStyle(Paint.Style.FILL);
        }

        @Override public boolean onTouchEvent(MotionEvent event) {
            int action = event.getActionMasked();
            int index = event.getActionIndex();
            if (action == MotionEvent.ACTION_DOWN) {
                activePointer = event.getPointerId(index);
                updateAxis(event.getX(index), event.getY(index));
                return true;
            }
            if (action == MotionEvent.ACTION_MOVE && activePointer >= 0) {
                int pointerIndex = event.findPointerIndex(activePointer);
                if (pointerIndex >= 0) updateAxis(event.getX(pointerIndex), event.getY(pointerIndex));
                return true;
            }
            if ((action == MotionEvent.ACTION_UP || action == MotionEvent.ACTION_POINTER_UP ||
                 action == MotionEvent.ACTION_CANCEL) &&
                (action == MotionEvent.ACTION_CANCEL || event.getPointerId(index) == activePointer)) {
                resetStick();
                activePointer = -1;
                return true;
            }
            return true;
        }

        private void updateAxis(float x, float y) {
            float dx = x - centerX;
            float dy = y - centerY;
            float length = (float)Math.sqrt(dx * dx + dy * dy);
            if (length > radius) {
                dx = dx / length * radius;
                dy = dy / length * radius;
            }
            axisX = dx / Math.max(1f, radius);
            axisY = dy / Math.max(1f, radius);
            knobX = centerX + dx;
            knobY = centerY + dy;
            nativeTouch(axisX, axisY, 4);
            invalidate();
        }

        void resetStick() {
            axisX = 0f;
            axisY = 0f;
            knobX = centerX;
            knobY = centerY;
            activePointer = -1;
            nativeTouch(0f, 0f, 5);
            invalidate();
        }
    }

    private final class WorldView extends GLSurfaceView implements GLSurfaceView.Renderer {
        private long previousFrame;

        WorldView() {
            super(MainActivity.this);
            setEGLContextClientVersion(3);
            setPreserveEGLContextOnPause(true);
            setRenderer(this);
            setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        }

        @Override public void onSurfaceCreated(javax.microedition.khronos.opengles.GL10 gl,
                                               javax.microedition.khronos.egl.EGLConfig config) {
            nativeInit(MainActivity.this.getAssets());
            previousFrame = System.nanoTime();
        }

        @Override public void onSurfaceChanged(javax.microedition.khronos.opengles.GL10 gl,
                                               int width, int height) {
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
