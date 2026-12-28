Zack & Wiki for PC
==================

You need your own disc of "Zack & Wiki: Quest for Barbaros' Treasure" (Wii, Europe) as a file:
ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS or NKit. This package contains nothing from the game.

Windows
  1. Extract the whole ZIP.
  2. Start ZackWiki.exe. If Windows warns about an unknown program: "More info", then "Run anyway".
  3. Choose the disc file or drop it onto the window.
  If the Microsoft Visual C++ runtime is missing, the program tells you and opens the page for it.

Linux
  1. Make ZackWiki-x86_64.AppImage executable (right click, Properties, Permissions) and start it.
  2. Choose the disc file or drop it onto the window.

Steam Deck
  1. Switch to desktop mode. Copy the AppImage and the disc file to the Deck.
  2. Make the AppImage executable. In Steam: Games, "Add a Non-Steam Game", choose the AppImage.
  3. Go back to gaming mode and start it. The file window works with the D-pad, A and B.

At the first start the game is built from your disc. This takes about one to ten minutes depending on your computer and needs 6 GB of space.
After that it starts right away and no longer needs the disc file. After an update it is rebuilt once, your save data stays.

Requirements
  64-bit processor with AVX2 (Intel from 2013, AMD from 2015), graphics card with Vulkan or Direct3D 12, 8 GB of memory recommended.
  Windows 10 or 11, or Linux with glibc 2.35 or newer (for example Ubuntu 22.04, SteamOS 3.5).

Where is what?
  Windows: %LOCALAPPDATA%\ZackWikiRecomp          Linux: ~/.local/share/ZackWikiRecomp
  UserData  settings and save data (nand)         mods  your own mods, one folder per mod
  spiel     the built game                        einrichtung.log  log, in case something goes wrong
  To remove the game, delete this folder. Back up UserData first if you want to keep your save data.

Languages: the start window and the game follow the language of your computer (English, German, French, Italian, Spanish).

The built game contains parts of your disc. Do not share it.

Source code: ZackWiki-Quellen.tar.xz, next to the package.
Linux: this guide and the licenses are inside the AppImage, unpack them with  ./ZackWiki-x86_64.AppImage --appimage-extract

Licenses: see the folder "lizenzen" (runtime GPL-3.0). Not a product of Capcom or Nintendo.
