# Preedit before an inline text object isn't drawn in a QML TextEdit

A minimal reproducer for a Qt Quick bug. In a `TextEdit`, preedit (IME composition) text isn't drawn when it sits right before an inline text object (U+FFFC with a custom `objectType`) and no plain text fragment comes before it in the block. That means the object starts the block, or it comes right after another object.

While the preedit is shown:
- the preedit isn't drawn;
- the object is drawn where the preedit starts, not after it;
- the rest of the line is cut short by the preedit's length.

Everything is drawn correctly again once the preedit is committed or cleared. On Android, where the keyboard composes every word, this shows up whenever someone types right before such an object.

Seen with Qt 6.11.0. The code involved is the same on Qt's `dev` branch.

## Build and run

### Desktop

```sh
cmake -S . -B build -DCMAKE_PREFIX_PATH=<path to Qt>/6.11.0/<platform>
cmake --build build
build/preedit-repro                        # interactive
build/preedit-repro --grab screenshots     # saves one screenshot per case
```

### Android

The bug shows up with any Android keyboard that composes words, such as Gboard or Samsung Keyboard. Put the cursor right before a box and type, or use the buttons.

You need the Qt for Android kit (here `android_arm64_v8a`), the desktop Qt kit of the same version, the Android SDK and NDK, and a JDK 17. Set `JAVA_HOME` if the JDK isn't on your path; Android Studio ships one.

```sh
export ANDROID_SDK_ROOT=<path to Android SDK>
export ANDROID_NDK_ROOT=$ANDROID_SDK_ROOT/ndk/<version>
<path to Qt>/6.11.0/android_arm64_v8a/bin/qt-cmake -S . -B build-android \
    -DQT_HOST_PATH=<path to Qt>/6.11.0/<desktop platform> \
    -DANDROID_SDK_ROOT=$ANDROID_SDK_ROOT -DANDROID_NDK_ROOT=$ANDROID_NDK_ROOT
cmake --build build-android --target apk
adb install -r build-android/android-build/preedit-repro.apk
adb shell am start -n org.qtproject.example.preedit_repro/org.qtproject.qt.android.bindings.QtActivity
```

Seen on Android 16 with Qt 6.11.0, NDK 27.2.12479018.

## The test document

The document holds three blocks:

```
[box] after text XYZ
[box][box] after text XYZ
plain text after text XYZ
```

The buttons send `QInputMethodEvent("hello", {Cursor, 5, 1})` at one of three positions: before the box at the start of line 1, before the second box on line 2, or inside the plain text on line 3. This is the event an Android keyboard sends for the word being typed.

## Results

| No preedit | Before the box at line start |
|---|---|
| ![](screenshots/0-no-preedit.png) | ![](screenshots/1-line-start.png) |

| Before a box after another box | Inside plain text (correct) |
|---|---|
| ![](screenshots/2-after-object.png) | ![](screenshots/3-plain-text.png) |

Expected on line 1: `hello[box] after text XYZ`. Actual: the box drawn where `hello` should start, then `after tex`.

## Cause

`QQuickTextNodeEngine::addTextBlock()` walks the block's fragments with `textPos`, which counts in layout positions, preedit included. The preedit gets drawn in one of two ways:

- a plain text fragment that ends where the preedit starts adds the preedit to its own range (`fragmentEnd += preeditLength`);
- the fallback after the loop draws it when `textPos <= block.position() + preeditPosition`.

The text-object branch does neither of these: it only does `textPos += text.size()`. When the preedit comes right before an object and no text fragment precedes it:
- the preedit is never drawn;
- the object is placed at the preedit's layout position;
- `textPos` stays `preeditLength` behind the layout, so `addText()` draws every later fragment in the block from shifted layout ranges.

## Proposed fix (untested)

In the object branch, draw the preedit before the object, the way the fallback after the loop does:

```diff
         if (text.contains(QChar::ObjectReplacementCharacter) && charFormat.objectType() != QTextFormat::NoObject) {
+#if QT_CONFIG(im)
+            // A preedit right before the object: no text fragment has taken it in,
+            // so draw it here, and keep textPos in step with the layout.
+            if (preeditLength > 0 && textPos == block.position() + preeditPosition) {
+                textPos = addText(block, block.charFormat(), textColor, colorChanges,
+                                  textPos, textPos + preeditLength,
+                                  selectionStart, selectionEnd);
+            }
+#endif
             QTextFrame *frame = qobject_cast<QTextFrame *>(textDocument->objectForFormat(charFormat));
```

A preceding text fragment that takes the preedit in moves `textPos` past it, so this doesn't draw the preedit twice. The fallback after the loop no longer fires either. `addTextObject()` then gets the object's layout position, as it already does after a text fragment that took in the preedit.
