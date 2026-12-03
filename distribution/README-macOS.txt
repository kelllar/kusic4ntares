Kusic Auto-Tune Suite - Pitch Correction
READ ME FIRST (macOS)
=====================

This is a plug-in: a voice tuner you use inside a music app (a "DAW"),
the same way you use a filter inside a photo app.

It is a preview build. It is free to try, it is not a finished product,
and it is not for sale.


--------------------------------------------------
1. WHAT YOU NEED
--------------------------------------------------

  - A Mac from 2011 or later, running macOS 11 or newer.
    Both Apple Silicon (M1/M2/M3...) and older Intel Macs work.
  - A music app. You probably already have one:

      Logic Pro ......... yes, works
      GarageBand ........ yes, works
      Ableton Live ...... yes, works
      FL Studio ......... yes, works
      Cubase / Nuendo ... yes, works
      Reaper ............ yes, works
      Studio One ........ yes, works
      Bitwig ............ yes, works

    Logic and GarageBand use a file type called "AU".
    Everything else uses a file type called "VST3".
    You do not need to understand this. Just pick the right row below.


--------------------------------------------------
2. UNZIP IT
--------------------------------------------------

Double-click the ZIP. macOS makes a normal folder.

Inside you will see:

  Pitch Correction/     <- the tuner
  KeyFinder/            <- optional extra (may not be in your download)
  README-macOS.txt      <- this file


--------------------------------------------------
3. PICK THE FILE FOR YOUR APP
--------------------------------------------------

  If you use Logic Pro or GarageBand:

      Pitch Correction/AU/Kusic Auto-Tune Suite.component

  If you use Ableton, FL Studio, Cubase, Reaper, Studio One or Bitwig:

      Pitch Correction/VST3/Kusic Auto-Tune Suite.vst3

  If you have no music app and just want to hear it work
  (only if this download includes a Standalone folder):

      Pitch Correction/Standalone/Kusic Auto-Tune Suite.app

A .component or .vst3 looks like one file but is really a folder.
Do not double-click it. Copy it. That is step 4.


--------------------------------------------------
4. COPY IT INTO THE RIGHT FOLDER
--------------------------------------------------

  .component  goes to:  ~/Library/Audio/Plug-Ins/Components
  .vst3       goes to:  ~/Library/Audio/Plug-Ins/VST3
  .app        goes to:  Applications  (only if included)

How to get to that folder in Finder:

  1. Click the Finder icon (the smiling face in the Dock).
  2. Press Shift + Command + G. A small box appears.
  3. Type or paste:   ~/Library/Audio/Plug-Ins
  4. Press Return.
  5. Copy your file from step 3 into "Components" or "VST3".

Do not see a "Components" or "VST3" folder inside Plug-Ins?

  1. Stay in the Plug-Ins folder.
  2. Menu: File > New Folder.
  3. Name it exactly "Components" or "VST3" (capital C, capital VST).
  4. Now copy your file in.

If macOS asks for your password, that is normal for some folders.
You can always use the folder above instead, it never needs a password.


--------------------------------------------------
5. RESTART YOUR APP, THEN LOOK FOR IT
--------------------------------------------------

  1. Quit your music app completely (Command + Q, not just the red dot).
  2. Open it again.
  3. Look for "Kusic" in the plug-in list, then
     "Kusic Auto-Tune Suite".

Most apps find it by themselves. If yours does not:

  Ableton Live ..... Preferences > Plug-ins > Rescan
                     (hold Option while clicking Rescan to rescan everything)
  FL Studio ........ Options > Manage plug-ins > Find more plug-ins
  Cubase ........... Studio > VST Plug-in Manager > click Update
  Reaper ........... Preferences > Plug-ins > VST > Re-scan
  Logic/GarageBand . just restart the app


--------------------------------------------------
6. IF YOUR MAC SAYS "CANNOT BE OPENED" OR "UNIDENTIFIED DEVELOPER"
--------------------------------------------------

That warning appears because this build is not signed by Apple. It is
expected, and it does not mean the file is broken.

  - For the standalone app: right-click (or Control-click) the app,
    choose "Open", then choose "Open" again in the box that appears.

  - Still blocked? Open System Settings > Privacy & Security, scroll down,
    and click "Open Anyway" next to the app name.

  - For AU/VST3 inside a DAW: usually nothing happens at all, it just
    works. If your DAW refuses to load it, try the other format from
    step 3 (VST3 is the more forgiving one).

Never turn off the Mac's security settings for this. You do not need to.


--------------------------------------------------
7. HOW TO USE IT (30 SECONDS)
--------------------------------------------------

  1. Put it on a vocal track, like any other plug-in.
  2. Sing or play. The middle circle shows the note it hears.
  3. Pick your voice type in the top left (Tenor, Alto, Soprano...).
     This is the single most important setting.
  4. Turn RETUNE SPEED down (left) for a hard, robotic tuning.
     Turn it up (right) for a natural, human sound.
  5. FLEX-TUNE nudges the whole performance up or down in small steps.

Start with a factory preset if the app shows one, then adjust.


--------------------------------------------------
8. KEYFINDER (OPTIONAL, ONLY IF PRESENT)
--------------------------------------------------

KeyFinder listens to a track, guesses the key, and can hand that key to
Pitch Correction. If your download has no KeyFinder folder, ignore this.

  KeyFinder/AU/Kusic KeyFinder.component  -> same Components folder
  KeyFinder/VST3/Kusic KeyFinder.vst3     -> same VST3 folder

If your download has no KeyFinder folder at all, that is normal — some
versions leave it out to keep the file smaller.

The tuner works perfectly well without it.


--------------------------------------------------
9. HOW TO REMOVE IT
--------------------------------------------------

  1. Quit your music app.
  2. Delete the file(s) you copied in step 4.
  3. Delete the app from Applications if you installed it.

Your saved presets live here (delete only if you want them gone):

  ~/Library/Application Support/Kusic Audio/kusic 4ntares/Presets
  ~/Library/Application Support/REA Tech/Pitch Correction  (legacy favourites path)


--------------------------------------------------
10. IF SOMETHING IS WRONG
--------------------------------------------------

Tell me:

  - what app you used, and the file type (AU or VST3)
  - what you sang or played, and which voice type you picked
  - what the middle circle showed, and what sounded wrong
  - a screen recording if you can, it saves a lot of guessing

Known limits, so you are not surprised:

  - There is a small delay (about 12 ms). That is normal for live tuning.
  - Live and Low modes cannot shape the formants; those two knobs fade out.
  - KeyFinder is a guess. On noise or drums it will say it is unsure.
  - Groups, Tone Volume and the preset browser are not built yet.


--------------------------------------------------
11. WINDOWS FRIENDS
--------------------------------------------------

There is no Windows build yet. Windows only uses the VST3 file type;
the AU file does not exist there. I will send a separate link once a
Windows build has actually been built and tested.

This preview contains no source code and no installer.
