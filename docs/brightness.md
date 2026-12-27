# Brightness

Settings has a brightness slider in its header, from 10 % to 100 %. Dragging it previews live. DONE saves it with the layout, and closing Settings any other way drops the preview.

![Brightness slider](screenshots/13_settings_brightness.png)

On the stock Waveshare ESP32-S3-Touch-LCD-7, the backlight is switched by the CH422G expander (EXIO2). It's on or off, with no PWM. So the dash dims by scaling every pixel's RGB values on its way to the panel (`dashcore/dimmer.cpp`). The slider works in perceived brightness: 50 % scales each channel by 0.73 (gamma 2.2). Because the backlight stays at full, black areas don't get any darker. On this mostly-black UI that's a small effect, but it's noticeable at night.

At 100 % the scaling is skipped entirely. Below 100 % it adds a few CPU cycles per redrawn pixel. Each brightness change redraws the whole screen once.

True backlight dimming needs PWM on the backlight driver. That means either a board mod (a wire from the backlight PWM pad to a free GPIO, as reported by Home Assistant users) or the 7B version of the board, which has PWM backlight control. The slider and setting would carry straight over to that.

Older saved layouts (config v1) are upgraded on boot. Brightness starts at 100 %, and everything else is kept.
