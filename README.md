# Fake Stream (kbit.fakestream)

Targets: Geode 6.x, Geometry Dash 2.2091, Windows + Android (32/64-bit).

## Build the single .geode for PC + phone
One `.geode` with Windows and Android binaries is produced by GitHub Actions
(`.github/workflows/build.yml`):

1. Create an empty GitHub repository and push this folder to it.
2. Open the *Actions* tab, run **Build Geode Mod** (or just push).
3. When it finishes, download the **Build Output** artifact: it contains `kbit.fakestream.geode`.
4. Put that file into the `geode/mods` folder (PC) or install it through Geode on Android.

## Local build (Windows only)
```
set GEODE_SDK=C:\path\to\geode\sdk
geode build
```

## If the build fails
Copy the first error from the Actions log and send it back; compile errors on a new Geode
version are usually one-line API differences.
