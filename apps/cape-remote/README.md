# Cape Remote

A phone app for the cape: it connects to the cape's own Bluetooth service,
shows what the cape is doing, and can change it. One code base for Android
and iOS.

The pod's buttons stay the stage control. The app is for looking, and for
choosing a preset by name, from a phone.

## What it does now

It finds the cape, connects, and shows:

- the presets by name, with the current one marked;
- whether the lights are on, and the brightness level;
- the cape's link to the keyboard, its frame rate, whether the pairing window
  is open, and when its firmware was built.

The screen follows the pod's buttons: press one and the app shows the change.

It can also change three things: tap a preset's name to choose it, switch the
lights on or off, and step the brightness down or up. The brightness cannot go
above the cape's own ceiling. A tap only asks; the screen changes when the cape
reports the new value, so the screen always shows what the cape is doing.

Reading needs no pairing. Changing something needs a phone that is paired with
the cape. The cape pairs only for one minute after buttons one and three on the
pod are held together for three seconds; within that minute, change something
in the app and accept the phone's own pairing prompt. After that the phone is
remembered. The rule and the reasons are in `firmware/cape-midi/src/Remote.h`.

The app holds the cape only while it is on the screen. The cape takes one
phone or tablet at a time, so an app left connected in a pocket would keep the
others out. Leave the app, or switch the screen off, and it lets go; come back
and it finds the cape again in a second or two.

Android and iOS show the same screen and follow the same rules. Because the
cape takes one at a time, a phone and a tablet take turns: whichever has the
app on its screen has the cape.

## How it is put together

| Folder | What it is |
|---|---|
| `shared` | Everything Android and iOS have in common, in Kotlin |
| `androidApp` | The Android app: the manifest, the permission prompt, one Activity |
| `iosApp` | The iOS app: an Xcode project with two short Swift files that show the shared screen |

In `shared/src/commonMain`:

- `CapeService.kt`: the service's identifiers and what the bytes of each value
  mean. Plain functions, tested on the PC. The cape's side of the same list is
  `firmware/cape-midi/src/Remote.h`; the two must agree.
- `CapeLink.kt`: the connection. Looks for the cape, connects, reads the
  values, follows their changes, writes what the screen asks for, and starts
  again when the connection goes.
- `App.kt`: the screen.

`shared/src/iosMain` holds the one function the Swift side calls to get that
screen.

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

## Build and install (iPad or iPhone, from a Mac)

The Xcode project is the one from JetBrains' Kotlin Multiplatform app template
with this app's names put in. It built on the first try, on 6 Dec 2026, with
Xcode 26.5.

What the Mac needs:

- Xcode, with the iOS platform installed. These library versions were made for
  Xcode 26.4 and are known to build with 26.5. Where a newer Xcode is the
  default, choose this one for a command with
  `export DEVELOPER_DIR=/Applications/Xcode-26.5.app/Contents/Developer`
  (the path is wherever that Xcode is).
- Java 17 or newer (`java -version` in Terminal must answer). Xcode itself does
  not use Java, but its build runs Gradle to compile the Kotlin, and Gradle is
  a Java program. A Java in `~/Library/Java/JavaVirtualMachines` is found
  without any setting.
- This repository.

Signing: an app only runs on a device if it is signed by an Apple account's
"team". The team's identifier is personal and stays out of the repository.
Make a file `iosApp/Configuration/Local.xcconfig` (git ignores it) with one line:

```
TEAM_ID=XXXXXXXXXX
```

The app's identifier, `org.hildner.caperemote`, is registered to one Apple
team. Anyone else building this adds a second line to that file with an
identifier of their own, such as `BUNDLE_ID=org.yourname.caperemote`.

In Xcode: open `iosApp/iosApp.xcodeproj`, choose the iPad as the place to run,
and press Run. Xcode first runs Gradle to turn the shared Kotlin into a
framework called Shared (the "Compile Kotlin Framework" step; the first time it
downloads the Kotlin compiler for iOS and takes several minutes), then builds
the two Swift files around it.

Or from Terminal, in `apps/cape-remote/iosApp`, with the iPad connected and
unlocked (`xcrun devicectl list devices` gives its identifier):

```
xcodebuild -project iosApp.xcodeproj -scheme iosApp -configuration Debug   -destination "platform=iOS,id=THE-IPADS-IDENTIFIER" -derivedDataPath ~/cape-derived   -allowProvisioningUpdates build
xcrun devicectl device install app --device THE-IPADS-IDENTIFIER   ~/cape-derived/Build/Products/Debug-iphoneos/"Cape Remote.app"
```

`-allowProvisioningUpdates` lets Xcode register the app's identifier with the
team and fetch what signing needs, as pressing Run does.

For a look without a device, build for a simulator
(`-sdk iphonesimulator -destination "platform=iOS Simulator,name=..."`). A
simulator has no Bluetooth, so the app says so and gets no further than
looking for the cape; it shows that the screen draws.

On the device, the first time: switch on Developer Mode (Settings, Privacy &
Security), and trust the developer under Settings, General, VPN & Device
Management if iOS asks. iOS asks about Bluetooth by itself when the app first
looks for the cape.

With a free Apple account an installed app stops opening after seven days and
has to be installed again from the Mac. A paid developer membership makes that
a year.

## Signing

Nothing that signs an app goes into this repository: no Android keystore, no
Apple certificate, provisioning profile or team identifier. `.gitignore` here
keeps them out. One thing to watch on the Mac: choosing a team in Xcode's
"Signing & Capabilities" page writes the team identifier into
`project.pbxproj`, which is in the repository. Use `Local.xcconfig` instead, or
undo that change before committing.
The debug build above is signed with a key Android Studio makes on each PC.
