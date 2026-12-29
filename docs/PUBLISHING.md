# Publishing a release of this fork

`scripts/publish.ps1` makes a release on your own PC: it builds, runs every test
with your disc image, packages the Windows zip, starts the packaged game, then
pushes the tag and publishes the release on GitHub. No GitHub Actions.
([RELEASE.md](RELEASE.md) describes the original project's own releases, with
Android and the online server; this fork does not use that script.)

## Once

1. Install GitHub CLI and log in:

       winget install GitHub.cli
       gh auth login

2. Create the public fork and make it this checkout's `origin` (the original
   project becomes `upstream`):

       gh repo fork --remote

The game takes its updates from the repository of `origin`: the script builds
the name into the published program (`DW4_PC_REPOSITORY`). A build made any
other way never looks for updates. The repository has to be public, because
players' games read the releases without a login.

## Every release

1. Raise `DW4_PC_RELEASE` at the top of `CMakeLists.txt`. The installed games
   compare this number with the newest release.
2. Write `docs/changelog/<release>.txt` (first line
   `Changelog (dd.mm.yyyy) - DW4_PC <release>`; the script fills in the date).
3. When the simulation, a menu of the game or the LAN messages changed, raise
   `kProtocol` in `src/game/netplay.cpp`, so different builds refuse each other
   instead of parting in the middle of a LAN game.
4. Commit everything, then:

       powershell -ExecutionPolicy Bypass -File scripts\publish.ps1 -DryRun
       powershell -ExecutionPolicy Bypass -File scripts\publish.ps1

The first command does everything but the publishing. The second asks before
anything leaves the PC. `-GameData FILE` names the disc image when it is not in
`dist\DW4_PC`; it is never packaged. When the last step fails after the tag was
pushed, run the script again.

The other PCs get the release at the next start of the game (F1, *Automatic
updates*) and install it when the game closes. A game without this updater, or
the original DW4_PC, needs the zip once by hand: extract it over the old folder.
The package holds no server pins, so it plays offline and over LAN only.
