# Cape Remote

A phone app for the cape: it connects to the cape's own Bluetooth service and
shows what the cape is doing. One code base for Android and iOS.

The pod's buttons stay the stage control. The app is for looking, and later
for choosing a preset by name, from a phone.

## What it does now

It finds the cape, connects, and shows:

- the presets by name, with the current one marked;
- whether the lights are on, and the brightness level;
- the cape's link to the keyboard, its frame rate, whether the pairing window
  is open, and when its firmware was built.

The screen follows the pod's buttons: press one and the app shows the change.

It only reads. Reading needs no pairing. **Not yet done:** changing anything
from the app, and the iOS app itself.

## How it is put together

| Folder | What it is |
|---|---|
| `shared` | Everything Android and iOS have in common, in Kotlin |
| `androidApp` | The Android app: the manifest, the permission prompt, one Activity |
| `iosApp` | Not there yet. An Xcode project, to be made on the Mac |

In `shared/src/commonMain`:

- `CapeService.kt`: the service's identifiers and what the bytes of each value
  mean. Plain functions, tested on the PC. The cape's side of the same list is
  `firmware/cape-midi/src/Remote.h`; the two must agree.
- `CapeLink.kt`: the connection. Looks for the cape, connects, reads the
  values, follows their changes, and starts again when the connection goes.
- `App.kt`: the screen.

The libraries: [Kotlin Multiplatform](https://kotlinlang.org/docs/multiplatform/)
compiles the shared Kotlin for both phones,
[Compose Multiplatform](https://kotlinlang.org/docs/multiplatform/compose-multiplatform.html)
draws the same screen on both, and [Kable](https://github.com/JuulLabs/kable)
gives one way of doing Bluetooth on both. The versions are in
`gradle/libs.versions.toml`, with a note on why they go together.

## Build and install (Android, from the PC)

Android Studio must be installed (it supplies Java and the Android SDK). On the
phone, switch on USB debugging and connect it with a USB cable.

In this folder (`apps\cape-remote`):

```
.\gradlew.bat installDebug                 build and put the app on the phone
.\gradlew.bat :shared:testAndroidHostTest  run the tests of CapeService on the PC
.\gradlew.bat assembleDebug                build androidApp\build\outputs\apk\debug\androidApp-debug.apk
```

Or from the top of the repository, by telling Gradle where the project is:

```
apps\cape-remote\gradlew.bat -p apps\cape-remote installDebug
```

The first build downloads Gradle, the Kotlin compiler and the libraries.

## Signing

Nothing that signs an app goes into this repository: no Android keystore, no
Apple certificate or provisioning profile. `.gitignore` here keeps them out.
The debug build above is signed with a key Android Studio makes on each PC.
