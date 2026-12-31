<img style="position:absolute;height:72px;margin:0px;padding:0;top:400px" height="72" src="doxygen/img/Logo.svg" alt="Cuarzo Core's logo"/>
<p align="left">
  <a href="https://github.com/CuarzoSoftware/Core/blob/main/LICENSE">
    <img src="https://img.shields.io/badge/license-LGPLv2.1-blue.svg" alt="Cuarzo Core is released under the LGPLv2.1 license." />
  </a>
  <a href="https://github.com/CuarzoSoftware/Core">
    <img src="https://img.shields.io/badge/version-0.1.0--alpha-brightgreen" alt="Current Cuarzo Core version." />
  </a>
</p>

# Core

> ⚠️ **Breaking API changes may happen until v0.1.0 is released.**

**Core** is a C++ library for Linux with the classes and utilities shared by every Cuarzo project, such as [Ream](https://github.com/CuarzoSoftware/Ream), [Kay](https://github.com/CuarzoSoftware/Kay), [Marco](https://github.com/CuarzoSoftware/Marco) and [Louvre](https://github.com/CuarzoSoftware/Louvre).

### Links

- [📖 C++ API Documentation](https://cuarzosoftware.github.io/Cuarzo/)
- [📦 Downloads](https://github.com/CuarzoSoftware/Cuarzo)
- [⚙️ Environment Variables](https://cuarzosoftware.github.io/Cuarzo/environment_page.html)
- [🧪 Testing](https://cuarzosoftware.github.io/Cuarzo/testing_page.html)

### Features

* **Event Loop** – Monitors file descriptors and timers, and can be woken up from other threads.
* **Objects and Weak References** – `CZObject`, and `CZWeak` pointers that are cleared when the object is destroyed.
* **Signals** – Typed signals whose subscriptions end by themselves when the subscriber is destroyed.
* **Events** – Pointer, keyboard, touch, touchpad gesture, graphics tablet, window and layout events, shared by apps and compositors.
* **Keyboard** – XKB keymaps, with the keys and modifiers being pressed.
* **Animations** – Time-based and spring animations, with easing functions and cubic Bézier curves.
* **D-Bus** – Shared sd-bus connections integrated into the event loop.
* **Background Work** – Runs blocking work, such as reading files or D-Bus calls, off the main thread.
* **Desktop Preferences** – Follows the light or dark color scheme, and the user's mouse settings.
* **Utilities** – Logging, bitsets, file descriptors, shared memory, dates, battery status and more.
