# CompileCheck

Type-checks `Source/` and `Plugins/` without Unreal, so a broken build is caught before it is pushed.

```
python3 Tools/CompileCheck/check.py                 # every module, editor build
python3 Tools/CompileCheck/check.py --files QRCharacter.cpp
python3 Tools/CompileCheck/check.py --config shipping
python3 Tools/CompileCheck/check.py --unity         # also one file per module (name clashes)
python3 Tools/CompileCheck/check.py --link          # also undefined functions and missing _API exports
python3 Tools/CompileCheck/check.py --lint          # also warnings that are not build errors
```

Needs clang 18 and Python 3. Nothing here is part of the game and Unreal never builds it.

## How it works

1. `uht.py` reads the project headers the way UnrealHeaderTool does. It reports reflection mistakes and writes the `.generated.h` files.
2. `check.py` copies `stubs/` to the work directory and compiles every `.cpp` against them with clang. MSVC errors that clang normally only warns about, such as shadowing (C4456 to C4459), are errors here.
3. `check.py` also checks what clang can't see: engine modules missing from `Build.cs`, dynamic delegates bound to functions that are not `UFUNCTION`s, `Replicated` properties missing from `GetLifetimeReplicatedProps`, and a pointer or `string_view` kept from `TCHAR_TO_ANSI(...)` and its relatives, whose text is freed at the end of that line.

4. Each source is parsed a second time with every inherited data member repeated in its class, because MSVC also reports a local that hides a member of a base class (C4458) and clang does not.

The whole game (376 files) takes about two and a half minutes on four cores; give it `--jobs`. A file that came out clean is remembered with the content of every header it read, so the next run only repeats what an edit can have changed. `--no-cache` checks everything again; `--cache DIR` or `QR_CHECK_CACHE` moves the memory (default: `qr-compile-check` in the system's temp folder). `--link` never uses it.

Do not check a tree while something is still writing to it: a header caught half-saved gives false errors. Copy it first.

A clean run does not prove the game builds. Most stubs were written from Epic's public UE 5.7 API pages, the rest by hand, so a wrong stub can hide a real error or report a false one. Unreal's own build is always the final word.

## Rules for stubs

The stubs only have value if they are as strict as the engine.

- **Where.** `stubs/<EngineModule>/<path used in #include>`. `<EngineModule>` is the `Build.cs` name of the module that owns the header (`Engine`, `UMG`, `SlateCore`, `AIModule`, `NavigationSystem`, ...). Define each type in the header where the engine really defines it.
- **Include chains matter.** Include what the real header includes, as far as this project could notice. If the real header only forward-declares a type, forward-declare it. Code that uses a type it never included must fail here as it does in Unreal.
- **Declare, don't implement.** No bodies unless type deduction needs one. `check.py` gives template members a body on its own.
- **Real signatures.** Real parameter types, defaults, `const`, `virtual`, overloads and access levels. `private` and `protected` stay that way. Never loosen a signature to make project code pass.
- **Real member names.** Declare the engine's real data members, private ones too, for classes the project derives from. A project local or parameter with the same name is a shadowing error in this project's build.
- **Reflection.** Mark reflected members with `UPROPERTY()` or `UFUNCTION()`, and overridable events with `UFUNCTION(BlueprintNativeEvent)` or `UFUNCTION(BlueprintImplementableEvent)`. `uht.py` reads them.
- **Boilerplate.** `UE_STUB_CLASS(UFoo, UFooBase)`, `UE_STUB_STRUCT(FFoo)` and `UE_STUB_INTERFACE(Foo)` stand in for `GENERATED_BODY`. Every `UObject` class needs its real constructor, which must be callable with no arguments or with `const FObjectInitializer& = FObjectInitializer::Get()`.
- **TObjectPtr.** Where the engine member is a `TObjectPtr`, use one. `const auto*` from a `TObjectPtr` getter is a real error.
- **Not modelled, or not real.** End any helper name the engine doesn't have with `_Stub`.

## Calibration

`0099a3c3` is the last commit known to build in Unreal. The stubs must accept it with no errors:

```
git archive 0099a3c3 QuietRiftEnigma/Source QuietRiftEnigma/Plugins QuietRiftEnigma/Config | tar -x -C <new empty folder>
python3 Tools/CompileCheck/check.py --root <that folder>/QuietRiftEnigma
```

They must also reject what Unreal rejected (checked 2026-12-22: the good commit gives 0 errors in 331 files, and each of these is reported at its line):

- `aaca6195`: C2440 and C3535 at `QRResourceForest.cpp:75`, C4459 at `QRCrashClearing.cpp:379`, C4458 at `QRHarvestableBase.cpp:449`.
- `e2095725`: `SurfaceCreature` undeclared at `QRCharacterTools.cpp:494`.
- `cf9123fe` (built by the user 2026-12-23, seven causes): C2487 at `QRCave.h:39`, `QRInventoryGridWidget.h:229` and `QRWreckHatch.h:49` (two static members in one statement of an exported class), C2662 at `QRGameMode.cpp:1457` (`GetNumPlayers` is not const), C2511 at `QRHotbarComponent.h:208` (a network function takes a UCLASS(Const) by a pointer that is not const), C2181 at `QRWayCheck.cpp:140` (`if (A) UE_LOG(...); else`). Warnings: C4263 and C4264 (`Rename`, `NotifyHit`), C4996 (`ShowFlagSettings`). The check let all of them through until then.
- `cdefb7a2` (`--link`): LNK2019 `FUniqueNetIdWrapper::ToString`, because `QuietRiftEnigma.Build.cs` did not list `CoreOnline`.
