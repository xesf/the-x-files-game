// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 xesf
package io.github.xesf.xfiles;

import android.app.NativeActivity;
import android.content.Context;
import android.os.Bundle;
import android.text.InputType;
import android.view.KeyEvent;
import android.view.View;
import android.view.ViewGroup;
import android.view.inputmethod.BaseInputConnection;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputConnection;
import android.view.inputmethod.InputMethodManager;

/**
 * The NativeActivity, with one thing it lacks: a view the on-screen
 * keyboard can type into. A NativeActivity has no editor, so the keyboard
 * gets a dummy connection and what is typed is lost. This 1x1 view takes
 * the keyboard's text and sends it on as key presses, which reach the
 * engine (libxfiles.so) like a physical keyboard's. Everything else is
 * the plain NativeActivity.
 */
public class XFilesActivity extends NativeActivity {
    private static final class TypingView extends View {
        TypingView(Context context) {
            super(context);
            take(false);
        }

        /* Focusable only while the game wants text, or the window would
         * bring the keyboard up on its own. */
        void take(boolean on) {
            setFocusable(on);
            setFocusableInTouchMode(on);
            if (on)
                requestFocus();
            else
                clearFocus();
        }

        @Override
        public boolean onCheckIsTextEditor() {
            return true;
        }

        private void key(BaseInputConnection ic, int code) {
            ic.sendKeyEvent(new KeyEvent(KeyEvent.ACTION_DOWN, code));
            ic.sendKeyEvent(new KeyEvent(KeyEvent.ACTION_UP, code));
        }

        @Override
        public InputConnection onCreateInputConnection(EditorInfo info) {
            // No suggestions and no composing: each letter arrives at once.
            info.inputType = InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD
                    | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS;
            info.imeOptions = EditorInfo.IME_FLAG_NO_EXTRACT_UI | EditorInfo.IME_FLAG_NO_FULLSCREEN
                    | EditorInfo.IME_ACTION_DONE;
            // Not a full editor: committed text goes out as key events.
            return new BaseInputConnection(this, false) {
                @Override
                public boolean deleteSurroundingText(int before, int after) {
                    for (int i = 0; i < Math.max(before, 1); i++)
                        key(this, KeyEvent.KEYCODE_DEL);
                    return true;
                }

                @Override
                public boolean performEditorAction(int action) {
                    key(this, KeyEvent.KEYCODE_ENTER);
                    return true;
                }
            };
        }
    }

    private TypingView typing;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        typing = new TypingView(this);
        addContentView(typing, new ViewGroup.LayoutParams(1, 1));
    }

    /** Called from the engine's thread (plat_text_input). */
    public void showKeyboard(final boolean show) {
        runOnUiThread(new Runnable() {
            @Override
            public void run() {
                InputMethodManager imm = (InputMethodManager) getSystemService(Context.INPUT_METHOD_SERVICE);
                if (imm == null)
                    return;
                if (show) {
                    typing.take(true);
                    imm.restartInput(typing);
                    imm.showSoftInput(typing, 0);
                } else {
                    imm.hideSoftInputFromWindow(typing.getWindowToken(), 0);
                    typing.take(false);
                }
            }
        });
    }
}
