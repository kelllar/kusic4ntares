Kusic Auto-Tune Suite - Pitch Correction
READ ME FIRST (Windows)
=======================

This is a plug-in: a voice tuner that runs inside a music app (a "DAW"),
the same way a filter runs inside a photo app.

It is a preview build. Free to try, not a finished product, not for sale.


--------------------------------------------------
1. WHAT YOU NEED
--------------------------------------------------

  - Windows 10 or Windows 11, 64-bit (almost every PC made since 2015).
  - A music app. These work:

      Ableton Live ... yes
      FL Studio ...... yes
      Cubase/Nuendo .. yes
      Reaper ......... yes
      Studio One ..... yes
      Bitwig ......... yes

    Windows always uses the file type called "VST3".
    The "AU" type in some instructions is Mac-only. Ignore it here.


--------------------------------------------------
2. UNZIP IT
--------------------------------------------------

Right-click the ZIP > "Extract All..." > Extract.

Inside you will see something like:

  Pitch Correction/    <- the tuner
  KeyFinder/           <- optional extra (may not be in your download)
  Standalone/          <- a .exe you can run without a DAW
  README-Windows.txt   <- this file


--------------------------------------------------
3. PICK WHAT YOU WANT
--------------------------------------------------

  To use it inside your music app:

      Pitch Correction/Kusic Auto-Tune Suite.vst3

  To try it with no music app at all:

      Standalone/Kusic Auto-Tune Suite.exe

A .vst3 looks like one file but is really a folder. Do not double-click
it. Copy it. That is step 4.


--------------------------------------------------
4. COPY THE VST3 INTO THE RIGHT FOLDER
--------------------------------------------------

Easiest, works for every user, no password needed:

  1. Open File Explorer.
  2. Click the address bar at the top, type this, press Enter:

         %LOCALAPPDATA%\Programs\Common\VST3

  3. If the "VST3" folder does not exist, create it:
     inside "Common" do right-click > New > Folder, name it VST3.
  4. Copy "Kusic Auto-Tune Suite.vst3" into it.

If you prefer the shared folder used by every account on the PC:

      C:\Program Files\Common Files\VST3\

  That one asks for administrator permission. The first option does not.
  Either location works.

For the standalone .exe: put it anywhere you like (Desktop, Documents).


--------------------------------------------------
5. RESTART YOUR APP, THEN LOOK FOR IT
--------------------------------------------------

  1. Close your music app completely (not just minimise it).
  2. Open it again.
  3. Look for "Kusic", then "Kusic Auto-Tune Suite".

If it does not appear:

  Ableton Live ... Preferences > Plug-ins > Rescan
  FL Studio ...... Options > Manage plug-ins > Find more plug-ins
  Cubase ......... Studio > VST Plug-in Manager > Update
  Reaper ......... Preferences > Plug-ins > VST > Re-scan
  Bitwig ......... Settings > Locations > Rescan

Also check that the folder you used in step 4 is listed in that same
plug-in settings page.


--------------------------------------------------
6. IF WINDOWS BLOCKS IT
--------------------------------------------------

This build is not signed with a paid Windows certificate, so Windows may
warn you.

  For the .exe:
    A blue "Windows protected your PC" box > click "More info" >
    "Run anyway".

  For the .vst3:
    Your DAW usually just loads it. If it refuses, add the folder from
    step 4 to the DAW's plug-in folders and rescan, or use the DAW's
    own "allow unsigned plug-ins" setting.

Do not turn off Windows security or your antivirus for this.

  If the app says VCRUNTIME140.dll or MSVCP140.dll is missing:
    Install the official "Microsoft Visual C++ 2015-2022 Redistributable
    (x64)" from Microsoft's own website, then reopen the app.
    Never download DLL files from random sites.


--------------------------------------------------
7. HOW TO USE IT (30 SECONDS)
--------------------------------------------------

  1. Put it on a vocal track, like any other plug-in.
  2. Sing or play. The middle circle shows the note it hears.
  3. Pick your voice type in the top left (Tenor, Alto, Soprano...).
     This is the most important setting.
  4. RETUNE SPEED left = hard robotic tuning, right = natural.
  5. FLEX-TUNE moves the whole performance up or down in small steps.


--------------------------------------------------
8. KEYFINDER (OPTIONAL, ONLY IF PRESENT)
--------------------------------------------------

KeyFinder guesses the key of a track and can send it to Pitch Correction.
Copy "Kusic KeyFinder.vst3" into the same VST3 folder.
The tuner works fine without it. If there is no KeyFinder folder in your
download, ignore this section.


--------------------------------------------------
9. HOW TO REMOVE IT
--------------------------------------------------

  1. Close your music app.
  2. Delete the .vst3 folder you copied in step 4 (and KeyFinder's, if any).
  3. Delete the .exe files.

Your presets live here (delete only if you want them gone):

  %APPDATA%\Kusic Audio\kusic 4ntares\Presets
  %APPDATA%\REA Tech\Pitch Correction  (legacy favourites path)


--------------------------------------------------
10. IF SOMETHING IS WRONG
--------------------------------------------------

Tell me:

  - which app you used
  - what you sang or played, and the voice type you picked
  - what the middle circle showed, and what sounded wrong
  - a screen recording if you can

Known limits:

  - About 12 ms of delay. Normal for live tuning.
  - Live and Low modes cannot shape formants; those knobs fade out.
  - KeyFinder is a guess, not a fact.
  - Groups, Tone Volume and the preset browser are not built yet.


--------------------------------------------------
11. MAC FRIENDS
--------------------------------------------------

This download is the Windows side. On a Mac you would use the same ZIP
but pick the "AU" or "VST3" file instead; see README-macOS.txt.

This preview contains no source code and no installer.
