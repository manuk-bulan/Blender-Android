package com.epai.oblender;

import android.annotation.SuppressLint;
import android.annotation.TargetApi;
import android.app.FragmentTransaction;
import android.app.NativeActivity;
import android.content.DialogInterface;
import android.content.pm.PackageManager;
import android.content.res.AssetManager;
import android.graphics.Color;
import android.graphics.PixelFormat;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.AttributeSet;
import android.util.Log;
import android.util.Xml;
import android.view.Gravity;
import android.view.KeyEvent;
import android.view.LayoutInflater;
import android.view.MotionEvent;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.view.View;
import android.view.ViewGroup;
import android.view.ViewGroup.MarginLayoutParams;
import android.view.WindowManager;
import android.view.WindowManager.LayoutParams;
import android.Manifest;
import android.content.Intent;
import androidx.core.app.ActivityCompat;
import android.os.Environment;
import android.provider.Settings;
import android.view.inputmethod.InputMethodManager;
import android.widget.Button;
import android.widget.Toast;
import androidx.appcompat.app.AlertDialog;
import androidx.core.content.ContextCompat;
import android.content.Context;

import androidx.annotation.NonNull;
import androidx.annotation.Nullable;

import androidx.fragment.app.Fragment;

import com.epai.oblfiles.InstallOBLFiles;
import com.epai.oblender.WindowGLSurfaceView.WindowGLSurfaceViewListener;
import com.epai.oblender.input.GodotEditText;
import com.epai.oblender.input.GodotInputHandler;

import org.xmlpull.v1.XmlPullParser;

import java.io.File;
import java.util.ArrayList;
import java.util.HashMap;
import java.util.List;
import java.util.Map;

import android.content.ClipboardManager;
import android.content.ClipData;

import org.libsdl.app.SDLActivity;

public class OBLNativeActivity extends NativeActivity
        implements WindowGLSurfaceViewListener,GodotRenderView {
    private final String TAG="OBLNativeActivity";
    static {
        System.loadLibrary("blender");
    }

    /**
     * A native method that is implemented by the 'native-lib' native library,
     * which is packaged with this application.
     */
    Map<Integer, WindowGLSurfaceView> mWindowFragmentMap = new HashMap<>();

    private OblSettingFragment mOblSettingFragment = null;
    private boolean mBooleanLastOblSettingFragmentVisible=false;

    public String getClipboard(boolean selection){
        // Never null: the engine uses the result without checking.
        ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        ClipData clip = clipboard.getPrimaryClip();
        if (clip == null || clip.getItemCount() == 0) {
            return "";
        }
        CharSequence text = clip.getItemAt(0).coerceToText(this);
        return text == null ? "" : text.toString();
    }

    public void putClipboard(String stringText,boolean selection){
        ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        ClipData clip = ClipData.newPlainText("label", stringText);
        clipboard.setPrimaryClip(clip);
    }

    public void SetValue(int type,int value){
        if (mOblSettingFragment == null) {
            return;
        }
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                mOblSettingFragment.SetValue(type,value);
            }
        });
    }

    public int GetAsyncKeyState(int type) {
        if (mOblSettingFragment == null) {
            if (type==100){
                return 0;
            }else if (type==101){
                return 0;
            }
            return 0;
        }
        return mOblSettingFragment.GetAsyncKeyState(type);
    }

    public void showWindow(int left, int top, int width, int height, int shape_type,String stringInfo) {
        Log.i("OBLNativeActivity", "打开窗体 1" + " " + shape_type + " " + width);
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                Log.i("OBLNativeActivity", "打开窗体 2" + " " + shape_type + " " + width);
                if(shape_type==3000){
                    //  打开键盘
                    showKeyboardApp(stringInfo,left,top,width,height);
                }else if (shape_type==4000){
                    //  关闭键盘
                    hideKeyboardApp();
                }
                else if (shape_type == 1001) {
                    //  左上角窗口
                    if (mOblSettingFragment == null) {

                        mOblSettingFragment = new OblSettingFragment(OBLNativeActivity.this);
                        LayoutParams lp = new LayoutParams();

//                        lp.flags |= WindowManager.LayoutParams.FLAG_NOT_TOUCH_MODAL;//    允许点击窗口外面穿透


                        lp.flags = LayoutParams.FLAG_NOT_FOCUSABLE;
                        lp.flags|= LayoutParams.FLAG_FULLSCREEN;
                        lp.flags|= LayoutParams.FLAG_LAYOUT_IN_SCREEN;
                        lp.flags|= LayoutParams.FLAG_LAYOUT_NO_LIMITS;
                        lp.flags|= LayoutParams.FLAG_LAYOUT_INSET_DECOR;
                        lp.flags|= LayoutParams.FLAG_NOT_TOUCH_MODAL;

                        lp.gravity = Gravity.LEFT | Gravity.BOTTOM;
                        // Sized in dp: 400 px is too small to hit on dense screens.
                        android.util.DisplayMetrics dm = getResources().getDisplayMetrics();
                        lp.width = Math.max(400, (int) Math.min(300 * dm.density, 0.7f * dm.heightPixels));
                        lp.height = lp.width;
                        lp.x = 80;
                        lp.y = 80;
                        getWindowManager().addView(mOblSettingFragment, lp);

                        mOblSettingFragment.setOBLSettingFragmentListener(new OblSettingFragment.OBLSettingFragmentListener() {
                            @Override
                            public void enterKey(int[] keys) {
                                ArrayList<String> strings = new ArrayList<>();
                                for (int i = 0; i < keys.length; i++) {
                                    strings.add(String.valueOf(keys[i]));
                                }
                                oblSetValue(String.join(",", strings));
                            }

                            @Override
                            public void enterKeyOff(int[] keys) {
                                ArrayList<String> strings = new ArrayList<>();
                                for (int i = 0; i < keys.length; i++) {
                                    strings.add(String.valueOf(keys[i]));
                                }
                                oblSetValueOff(String.join(",", strings));
                            }

                            @Override
                            public void enterKeyOn(int[] keys) {
                                ArrayList<String> strings = new ArrayList<>();
                                for (int i = 0; i < keys.length; i++) {
                                    strings.add(String.valueOf(keys[i]));
                                }
                                oblSetValueOn(String.join(",", strings));
                            }

                            @Override
                            public void closeFragment() {
                                mOblSettingFragment.setVisibility(View.INVISIBLE);
                            }
                        });
                        hideToolbar();
                    }
                    if (mOblSettingFragment.getVisibility() != View.VISIBLE) {
                        mOblSettingFragment.setVisibility(View.VISIBLE);
                        hideToolbar();
                    }
                } else {
                    if (width >= 0) {
                        if (mWindowFragmentMap.containsKey(shape_type)) {
                            mWindowFragmentMap.get(shape_type).setVisibility(View.VISIBLE);
                        } else {
                            Log.i("OBLNativeActivity", "打开窗体 3" + " " + shape_type + " " + width);
                            WindowGLSurfaceView windowFragment = new WindowGLSurfaceView(OBLNativeActivity.this.getBaseContext());
                            Log.i("OBLNativeActivity", "打开窗体 3 1" + " " + shape_type + " " + width);
                            windowFragment.setListener(OBLNativeActivity.this);
                            Log.i("OBLNativeActivity", "打开窗体 3 2" + " " + shape_type + " " + width + windowFragment);
                            mWindowFragmentMap.put(shape_type, windowFragment);
                            Log.i("OBLNativeActivity", "打开窗体 3 3" + " " + shape_type + " " + width);
                            LayoutParams lp = new LayoutParams();
                            Log.i("OBLNativeActivity", "打开窗体 3 4" + " " + shape_type + " " + width);
                            lp.type = LayoutParams.TYPE_APPLICATION_PANEL;
                            Log.i("OBLNativeActivity", "打开窗体 3 5" + " " + shape_type + " " + width);
                            lp.flags = LayoutParams.FLAG_NOT_FOCUSABLE |
                                    LayoutParams.FLAG_NOT_TOUCHABLE |
                                    LayoutParams.FLAG_NOT_TOUCH_MODAL |
                                    LayoutParams.FLAG_ALT_FOCUSABLE_IM;
                            //   重要修改 ，将窗体修改成这种 FLAG_ALT_FOCUSABLE_IM ，才能在子窗体中弹出键盘，并且键盘在子窗体之上
                            Log.i("OBLNativeActivity", "打开窗体 3 6" + " " + shape_type + " " + width);
                            getWindowManager().addView(windowFragment, lp);
                            Log.i("OBLNativeActivity", "打开窗体 4" + " " + shape_type + " " + width);
                        }
                    } else {
                        Log.i("OBLNativeActivity", "打开窗体 5" + " " + shape_type + " " + width);
//                    WindowWindow windowFragment = mWindowFragmentMap.get(shape_type);
//                    windowFragment.getDialog().show();
//                    mWindowFragmentMap.get(shape_type).setVisibility(View.VISIBLE);
                        Log.i("OBLNativeActivity", "打开窗体 6" + " " + shape_type + " " + width);
                        if (mWindowFragmentMap.containsKey(shape_type)) {
                            WindowGLSurfaceView closing = mWindowFragmentMap.get(shape_type);
                            closing.setVisibility(View.INVISIBLE);
                            if (closing.lostWindow != 0) {
                                closing.lostWindow = 0;
                                updateSurfaceDestroyed(closing.getHolder().getSurface());  // The engine waits for it.
                            }
                            Log.i("OBLNativeActivity", "打开窗体 7" + " " + shape_type + " " + width);
//                        int lastIndex=mWindowFragmentMap.size()-1;
                            Log.i("OBLNativeActivity", "打开窗体 8" + " " + shape_type + " " + width);
//                        if (mWindowFragmentMap.get(lastIndex).getVisibility()==View.VISIBLE)
                            {
                                Log.i("OBLNativeActivity", "打开窗体 9" + " " + shape_type + " " + width);
//                            WindowGLSurfaceView windowGLSurfaceView=mWindowFragmentMap.get(lastIndex);
//                            WindowManager.LayoutParams params=(WindowManager.LayoutParams)windowGLSurfaceView.getLayoutParams();
//                            params.type=LayoutParams.TYPE_APPLICATION;
//                            getWindowManager().updateViewLayout(windowGLSurfaceView,params);
//                            getWindowManager().removeView(windowGLSurfaceView);
//                            mWindowFragmentMap.remove(lastIndex);
//                            windowGLSurfaceView=null;
                                Log.i("OBLNativeActivity", "打开窗体 10" + " " + shape_type + " " + width);
                            }
                        }
                    }
                }
            }
        });
    }

    private final TouchCursor mTouchCursor = new TouchCursor(this);
    private final SideMargin mSideMargin = new SideMargin(this);
    private final MemoryWatch mMemoryWatch = new MemoryWatch(this, this::cacheUsed);

    /** Called by name from libblendertouch.so, on the engine thread. */
    public void onTouchCursor(int x, int y, boolean visible) {
        mTouchCursor.set(x, y, visible);
    }

    /** Called by name from libblendertouch.so, on the engine thread. */
    public String getStorageList() {
        return StorageList.read(this);
    }

    /** Called by name from libblendertouch.so, on the engine thread. */
    public void onTouchMode(boolean mouse) {
        runOnUiThread(() -> Toast.makeText(this,
                mouse ? R.string.touch_mouse : R.string.touch_direct, Toast.LENGTH_SHORT).show());
    }

    private static boolean sRunning = false;
    private boolean mHasEngine = false;

    /** Is Blender open in this process, on the screen or not? */
    static boolean isRunning() {
        return sRunning;
    }

    @Override
    protected void onDestroy() {
        if (!mHasEngine) {
            super.onDestroy();
            return;
        }
        sRunning = false;
        stopService(new Intent(this, KeepAliveService.class));
        Splash.hide();
        mTouchCursor.remove();
        mSideMargin.remove();
        super.onDestroy();
    }

    /** Called by name from libblender.so (v0.0.5): is (x, y) in the corner that opens the key panel? */
    public boolean isInBottomLeft(int width, int height, int x, int y) {
        // 0.6 cm square, as in the original app.
        float size = getResources().getDisplayMetrics().xdpi / 2.54f * 0.6f;
        return x <= size && y >= height - size;
    }

    /** Called by name from libblender.so (v0.0.5). */
    public int GetDPI() {
        return getResources().getDisplayMetrics().densityDpi;
    }

    public void SetCursorPosition(long x,long y){
        Log.i(TAG,"SetCursorPosition "+x+" "+y);
    }

    @Override
    public void updateSurface(SurfaceHolder holder) {
        WindowGLSurfaceView view = viewOf(holder);
        if (view != null && view.lostWindow != 0) {
            restoreWindow(view.lostWindow, holder.getSurface());
            view.lostWindow = 0;
            return;
        }
        updateSurface(holder.getSurface());
    }

    @Override
    public void updateSurfaceDestroyed(SurfaceHolder holder) {
        WindowGLSurfaceView view = viewOf(holder);
        if (view != null && view.getVisibility() == View.VISIBLE) {
            // Not closed by the engine: the app is leaving the screen.
            try {
                view.lostWindow = nativeWindow(holder.getSurface());
            } catch (UnsatisfiedLinkError e) {
                Log.w(TAG, "Session is not kept", e);
            }
        }
        updateSurfaceDestroyed(holder.getSurface());
    }

    private WindowGLSurfaceView viewOf(SurfaceHolder holder) {
        for (WindowGLSurfaceView view : mWindowFragmentMap.values()) {
            if (view.getHolder() == holder) {
                return view;
            }
        }
        return null;
    }

    /** In libblendertouch.so: the engine's window for this surface. */
    private native long nativeWindow(Surface surface);

    /** In libblendertouch.so: bytes of Blender's memory that are kept on storage. */
    private native long cacheUsed();

    /** In libblendertouch.so: gives a window of the engine a new surface. */
    private native void restoreWindow(long lostWindow, Surface surface);

    @Override
    public void hideWindow(WindowWindow windowWindow) {
        windowWindow.setVisibility(View.INVISIBLE);
    }

    public native String stringFromJNI();

    public native void initial(String stringPath,String stringPython);

    public native void updateSurface(Surface surface);

    public native void updateSurfaceDestroyed(Surface surface);

    public native void oblSetValue(String stringValue);

    public native void oblSetValueOn(String stringValue);

    public native void oblSetValueOff(String stringValue);

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        if (!StartupActivity.isEngineStarted()) {
            // Android ended the process while Blender was away and now reopens only this screen.
            // The engine does not start without the preparations made there.
            super.onCreate(null);
            startActivity(new Intent(this, StartupActivity.class));
            finish();
            return;
        }
        sRunning = mHasEngine = true;
        setContentView(R.layout.activity_main);
//        android.app.FragmentTransaction fragmentTransaction=getFragmentManager().beginTransaction();
//        fragmentTransaction.add(fragment,"Fragment");
//        fragmentTransaction.commit();
//        fragment.show(getFilesDir(),"43");

        hideToolbar();

        initialEditText();

        // Example of a call to a native method

        AssetManager assetManager=getAssets();
        String strHomePath = getExternalFilesDir("obl").getAbsolutePath()+ File.separator;
        String strConfigPath=getFilesDir().getAbsolutePath()+File.separator;
        Intent intent=getIntent();
        if (intent!=null){
            strHomePath=intent.getStringExtra("HomePath");
            strConfigPath=intent.getStringExtra("ConfigPath");
        }
        mMemoryWatch.logTo(new File(strHomePath, "Logs/cache.txt"));
        initial(strHomePath,strConfigPath);

        //  监听键盘弹出和隐藏
        SoftKeyBoardListener.setListener(this, new SoftKeyBoardListener.OnSoftKeyBoardChangeListener() {
            @Override
            public void keyBoardShow(int height) {
                if (mOblSettingFragment!=null){
                    mBooleanLastOblSettingFragmentVisible=mOblSettingFragment.getVisibility()==View.VISIBLE;
                    if (mBooleanLastOblSettingFragmentVisible){
                        mOblSettingFragment.setVisibility(View.INVISIBLE);
                    }
                }else{
                    mBooleanLastOblSettingFragmentVisible=false;
                }
                ScreenUtils.fullScreen(getWindow());
            }

            @Override
            public void keyBoardHide(int height) {
                ScreenUtils.fullScreen(getWindow());
                if (mOblSettingFragment!=null){
                    if (mBooleanLastOblSettingFragmentVisible){
                        mOblSettingFragment.setVisibility(View.VISIBLE);
                    }
                }
            }
        });

        super.onCreate(savedInstanceState);
        mSideMargin.apply();
        Splash.show(this);
    }

    private void hideToolbar() {
        ScreenUtils.fullScreen(getWindow());
    }

    @Override
    protected void onResume() {
        //Hide toolbar
        hideToolbar();

        super.onResume();
        stopService(new Intent(this, KeepAliveService.class));
        if (mHasEngine) {
            mMemoryWatch.start();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        mMemoryWatch.stop();
        if (sRunning && !isFinishing()) {
            try {
                startService(new Intent(this, KeepAliveService.class));
            } catch (RuntimeException e) {
                Log.w(TAG, "Cannot ask Android to keep the app", e);
            }
        }
    }


    @Override
    protected void onStart() {
        super.onStart();
    }

    private GodotEditText mGodotEditText=null ;
    private GodotInputHandler inputHandler=null;

    private void initialEditText(){
        if (mGodotEditText==null){
            inputHandler = new GodotInputHandler(this);

            mGodotEditText=new GodotEditText(OBLNativeActivity.this);

            ViewGroup.LayoutParams layoutParams=new LayoutParams();
            layoutParams.height=200;
            layoutParams.width=500;
            mGodotEditText.setLayoutParams(layoutParams);
            mGodotEditText.setBackgroundColor(Color.TRANSPARENT);
            mGodotEditText.setTextColor(Color.valueOf(0.0f,0.0f,1.0f).toArgb());

            LayoutParams lp = new LayoutParams();
            lp.gravity = Gravity.LEFT | Gravity.BOTTOM;
            lp.width = 500;
            lp.height = 200;
            lp.x = 80;
            lp.y = 80;
            getWindowManager().addView(mGodotEditText,lp);

            mGodotEditText.setView(this);

            mGodotEditText.setVisibility(View.GONE);
        }
    }

    public void showKeyboardApp(String p_existing_text, int p_type, int p_max_input_length, int p_cursor_start, int p_cursor_end) {
        Log.i(TAG,"showKeyboardApp 1 "+p_existing_text+" "+p_type+" "+p_max_input_length+" "+p_cursor_start+" "+p_cursor_start);
        if (mGodotEditText != null) {
            mGodotEditText.showKeyboard(p_existing_text, GodotEditText.VirtualKeyboardType.values()[p_type], p_max_input_length, 0, p_existing_text.length());
        }
        Log.i(TAG,"showKeyboardApp 2");

        InputMethodManager inputMgr = (InputMethodManager)getSystemService(Context.INPUT_METHOD_SERVICE);
        inputMgr.toggleSoftInput(InputMethodManager.SHOW_FORCED, 0);
    }

    public void hideKeyboardApp() {
        if (mGodotEditText != null)
            Log.i(TAG,"showKeyboardApp 3");
            mGodotEditText.hideKeyboard();
        Log.i(TAG,"showKeyboardApp 4");
    }

    @Override
    public View getView() {
        return getWindow().getDecorView();
    }

    @Override
    public void initInputDevices() {

    }

    @Override
    public void startRenderer() {

    }

    @Override
    public void onActivityPaused() {

    }

    @Override
    public void onActivityStopped() {

    }

    @Override
    public void onActivityResumed() {

    }

    @Override
    public void onActivityStarted() {

    }

    @Override
    public GodotInputHandler getInputHandler() {
        return inputHandler;
    }

//    @Override
//    public void configurePointerIcon(int pointerType, String imagePath, float hotSpotX, float hotSpotY) {
//
//    }
//
//    @Override
//    public void setPointerIcon(int pointerType) {
//
//    }
//
//    @Override
//    public boolean canCapturePointer() {
//        return false;
//    }
}
