# NeoDial user guide

NeoDial is replacement firmware for the Fosi DAP Neo, built around its wheel. An orange pointer stays still and the content moves under it, one step per click. **Turning only looks; pressing OK acts.**

NeoDial is unofficial. It isn't made, endorsed or supported by Fosi Audio.

## Before you install

- **Know the way back.** The surest way back to the stock firmware is a backup of your own player, made in recovery mode before you install. See [Going back to the stock firmware](going-back-to-stock.md). If you skip the backup, each release also carries Fosi Audio's official stock firmware, for emergencies only; its tool needs a Windows computer.
- **Music goes on the microSD card**, FAT32 or exFAT, in any folder layout. NeoDial keeps its library, covers and settings in a hidden `.echo` folder on the card, so leave some free space. If the card is full, it says so and saves nothing.
- Charge the player before installing.

## Installing

1. Download the latest `DP3_Vnnn.IMG` from the [releases page](https://github.com/austinsomer/NeoDial/releases/latest).
2. Connect the Neo to your computer with a data USB cable, and copy the file to the top level of its internal storage, not the microSD card. On a Mac, also delete the `._DP3_Vnnn.IMG` file macOS leaves next to it, if you can see it.
3. Eject, unplug, and switch the Neo off and on. The stock firmware installs the file, deletes it and starts NeoDial.

On the first start, NeoDial scans the card, finds the album covers and builds the radio stations. That takes a while on a big library; later starts are quick.

## Updating

1. While NeoDial runs, connect the Neo to your computer, pick Storage, and copy the new `DP3_Vnnn.IMG` to the top level of the internal storage.
2. Eject both drives and leave the cable in. NeoDial installs the update, showing a percentage and a grid that fills to match, then restarts by itself. Don't turn it off before it's done.
3. Unplug once it has started. If you pulled the cable earlier, it switches off instead: switch it on yourself. If you copied music along with the update, NeoDial finds it and scans it now.

NeoDial installs the highest-numbered `DP3_Vnnn.IMG` it finds. Once it's installed, NeoDial deletes that file and any older `DP3_V` images, so a leftover can't put an older version back. It never installs a stock Fosi image. If an install fails or the file isn't a NeoDial image, it says so and leaves the file where it is.

## Controls

| Control | Screen on | Screen off |
|---|---|---|
| Turn the wheel | Move one step per click | Nothing |
| OK, press | Act on what's under the pointer | Play / pause |
| OK, hold | Go back one level | Nothing |
| Vol + / Vol −, press | Volume one step up or down | The same |
| Vol + / Vol −, press then turn | For a moment after a press, the wheel changes the volume | The same |
| Vol +, hold | Next song; on a song in the Library while music plays, play it next | Next song |
| Vol −, hold | Back to the start of the song, or the previous song in its first 3 seconds | The same |
| Vol + / Vol −, hold, in a book or podcast | 30 seconds forward / 15 seconds back | The same |
| Power, press | Screen off | Screen on, at the lock screen |
| Power, hold 2 s | Switch off | Switch off |

Keep spinning the wheel fast and it moves further: a letter at a time in the Library's A–Z lists. This starts after about 12 quick clicks in one direction, so a short flick still moves one step per click.

A title too long for its row waits a second, glides sideways to show the rest, and comes back. It does this twice, then rests until you move. Now Playing does the same for a long song, artist or album name. Reduce motion turns it off.

Every menu and list loops round: turning on past the last item comes back to the first, and turning back from the first goes to the last. A fast spin stops on the last item first, so you see the end before it wraps.

Music keeps playing with the screen off, and the wheel does nothing then, so it's safe in a pocket.

When a song is loaded, turning the screen on shows the lock screen: the time, the cover or the live spectrum, and the song. Turn the wheel about eight clicks either way to unlock it and go to Home. A padlock opens at the bottom as you turn, and closes again if you stop. Holding OK unlocks straight away. OK plays and pauses. Settings → Display → Lock screen changes the picture or turns the lock screen off.

## Home

Home is a dial of sources. Each click of the wheel moves to the next source. The dial loops, so turning on past Settings comes back to Library. The top half shows what's on the source under the pointer. OK opens it.

The sources are Library, Playlists (when the card has some), Playing (while something is loaded), Radio, Books and Podcasts (when the card has some), and Settings.

Leave the pointer on Playing for five seconds and the dial sinks away to show Now Playing. A paused song stays paused. Hold OK to bring the dial back.

The bar along the top of every screen shows the battery, with its percentage beside it, and a play or pause mark while a song is loaded. Home shows the time on the left.

## Library

Plain lists of everything: Playlists (`.m3u` and `.m3u8` files), Songs, Artists, Album artists, Albums, Genres, Folders (the card's own folders) and Audiobooks. Every list below the menu starts with "‹ Back". OK on a song plays that list from there, in order.

**Play next**: while a song is playing, hold Vol + on another song to line it up. The first one plays when the current song ends, and more follow in the order you add them; then the list you were playing carries on. Letting go before the bar fills cancels it. The songs waiting show in the Queue on Now Playing. It does not work with a radio station, a book or a podcast playing, where holding Vol + skips as usual, or jumps ahead in a book or podcast.

Playlists and Songs also have a **Shuffle** row, one step up from the first song. It plays the whole list in random order. Playlists on Home opens the list of playlists directly.

**Making playlists**: hold Vol − on a song, album, artist, genre or folder in the Library. Pick a playlist, or New playlist and then one of the suggested names. An album or artist adds all its songs at once (up to 500), leaving out songs the playlist already has. Letting go before the bar fills cancels it.

- To start an empty one, open Playlists and choose **New playlist**.
- To take a song out, open the playlist, hold Vol − on the song and choose Remove.
- To add the song that's playing, or to delete a playlist, hold Vol − on the playlist's name.

Playlists are saved on the card as `/Playlists/<name>.m3u8`, so other players and apps can read them. A playlist that's playing has to stop before you can remove songs from it or delete it. Its Radio station picks up changes after the next Rescan music.

## Now Playing

The cover, the song, the artist and album, and the time. The cover fills the width of the screen and fades into the theme; the battery and play signs appear over it while you turn the wheel, and stay when the battery is at 10% or less. In the cover view, holding Vol + or Vol − moves the cover toward the song it will skip to, and the skip slides that song's cover in; it stays still within an album. Turning raises a dial of controls along the bottom:

- **Play/Pause**, where it rests.
- **Position**: OK grabs it, turning moves the marker while the music plays, and OK jumps there.
- **Queue**: the songs coming up. Pick one to play it now or next.
- **Shuffle/Repeat**: Off, Shuffle songs, Shuffle albums, Repeat all, Repeat one.
- **View**: OK switches between the cover and the live spectrum.
- **Favourite**: marks the song. Favourites become a radio station after a rescan.

The dial sinks again after 2 seconds without a turn. OK on Play/Pause pauses or plays.

## Radio

Your library as radio stations: Everything, each playlist, Favorites, your biggest genres and decades, Forgotten (albums you haven't played in six months), Unplayed and Late night (what you play after 22:00). Each appears once there's enough music for it; the ones that need listening history come with time. Turn the wheel to tune; between stations you hear static. Each station plays on a schedule, so tuning in joins a song partway through, like real radio. OK on a station opens Now Playing with it.

Settings → Sound → Radio stations shows, hides, moves and adds stations (by genre, decade or artist).

## Books and Podcasts

Put audiobooks in a top-level folder called `Audiobooks` and podcasts in one called `Podcasts`. They then get their own sources on Home, and they remember where you stopped. Audiobooks are in the Library menu too. To take them off both, set Settings, Display, Audiobooks to Hidden; the files stay on the card.

Holding Vol + jumps 30 seconds forward and holding Vol − 15 seconds back. A jump past the end of a file goes on in the next one. Your places are kept in two files on the card, so an interrupted save can't lose them.

## Sleep sounds

Utilities on Home opens Sleep sounds: Rain, Thunderstorm, Waves, Crickets, Fire and Brown noise. OK on a sound plays it over and over without a gap, and OK again stops it. Music stops when a sound starts, and starting a song stops the sound.

**Timer**, below the sounds, is how long a sound plays: Off, 15, 30, 45, 60, 90 or 120 minutes. It starts by itself with the first sound, and the volume goes down slowly in the last minute. Utilities also has the **Sleep timer** for music, the same one as in Settings.

With the screen off, OK stops the sound and starts it again, and holding a volume button changes to the next or previous sound. Unplugging the headphones or losing the Bluetooth connection stops it.

The sounds are files on the card, in `/.echo/sounds`. All but Brown noise are real recordings, free to use; [sounds.md](sounds.md) says where they come from and how to make the files. Leave the folder alone when you tidy the card.

## Alarm

Utilities on Home opens Alarm. OK on Hour or Minute takes hold of it, the wheel changes it, and OK again sets it, turns the alarm on and shows how long until it rings.

| Row | What it does |
|---|---|
| Alarm | On or Off |
| Hour, Minute | When it rings |
| Repeat | Once, Every day, Weekdays or Weekends |
| Sound | Sunrise, Chimes, Harp and Music box are gentle. Beeps, Bells, Buzzer and Siren aren't. Playlist, Artist and Album wake you with music |
| Volume | The alarm's own volume. It climbs to it over half a minute |

OK on a sound plays it so you can hear it; OK again stops it. A playlist or an artist plays shuffled, an album from the first song. If the music isn't on the card any more, a tone rings instead.

When it rings, **turn the wheel to stop it** or press **OK to snooze** for nine minutes. The power button snoozes too, and the volume buttons change the alarm's volume. If nobody answers it stops after 20 minutes.

The player has no speaker and can't wake itself up, so for the alarm to be heard:

- Leave it on. The screen can be off, and Auto off waits while an alarm is set. Turning it off by hand asks you to hold the button twice.
- Leave headphones or a speaker connected, by cable or Bluetooth.
- Don't leave it open as a drive on a computer.
- Set the clock first (Settings, System, Time and date).

The tones are files in the same folder as the sleep sounds.

## Bluetooth

Settings → Bluetooth → On, then Pair new device. It searches right away and lists the devices you haven't paired yet; put your headphones in pairing mode and pick them. Once they connect, you're back on the Bluetooth screen. If headphones are connected already, it asks before disconnecting them, because the player can't search while connected.

The Bluetooth screen lists the devices you've paired, most recent first. Nearby means a search found it, and Not found means the last try to connect failed. No label means it hasn't been tried since Bluetooth started. NeoDial reconnects to the last headphones by itself; any paired device can be connected, disconnected or forgotten from its own page.

Headphone buttons for play, pause, next and previous work. So do volume buttons, on headphones that pass them on. When the headphones disconnect, for example back in their case, the sound pauses within a few seconds. When they connect again it plays on by itself, unless you paused it yourself or disconnected them on the Bluetooth screen. Settings → Sound → On reconnect turns that off; the play button on the headphones still works.

## Connecting to a computer or phone

When you plug the Neo into a computer or phone, it asks what to be:

- **Storage**: the microSD card and the internal storage show up as drives, for copying music or an update.
- **DAC**: a USB sound card, playing through the Neo's headphone output (see below).
- **Charge only**: it just charges and keeps playing.

Turn to one and press OK. Holding OK, or waiting 5 seconds, picks the one marked in orange: Settings → System → USB mode (Storage or DAC). Turn Settings → System → Ask when connected off to always use USB mode without asking. A charger that isn't a computer doesn't ask.

In Storage mode the screen shows USB and bars that rise while files move. Wait while it says "Copying". Eject both drives on the computer, and pull the cable when the check mark and "Safe to unplug" appear. If you only unmount the drives, the player can't tell, and the check mark doesn't appear.

## Charging

While the cable is in, the battery at the top of the screen carries a lightning bolt. Plugging in with the screen off turns the screen on: the player stays locked and shows a large battery with its level. The screen goes off again after the Screen timeout. Plugging in with the screen on shows "Charging" for a moment.

The large battery also takes the place of the cover or spectrum when you wake the player on a cable with nothing playing. While music plays, the lock screen keeps its usual picture and says LOCKED · CHARGING at the top.

Turning the player off with the cable in, or plugging a cable into a player that is off, shows OFF with the large battery. The screen goes dark after 5 seconds and any button lights it. Hold Power for 2 seconds to turn the player on. Pulling the cable switches it off completely.

## Using the Neo as a USB DAC

1. Plug in the USB cable and pick DAC. The Neo shows "USB DAC". No driver is needed on Windows 10 and later, macOS, Linux or Android.
2. On the computer, choose **NeoDial** as the sound output.
3. Start low. The DAC has its own volume, separate from music, starting at 30 of 50 and remembered for next time. The computer's volume works too.

| Control | In DAC mode |
|---|---|
| Turn the wheel | Volume |
| Vol + / Vol −, press | Volume one step |
| Vol +, hold / Vol −, hold | Next / previous song on the computer |
| OK, press | Play / pause on the computer |
| OK, hold | Leave DAC mode (or unplug) |
| Power, press | Screen off and on |

It plays 16 or 24-bit at 44.1 or 48 kHz; set the computer to 48 kHz if it offers higher rates. The equalizer doesn't apply. The screen goes off by itself after the Screen timeout.

## Settings

Settings opens on Bluetooth and four groups, each showing its most useful value. OK opens a group; "‹ Back" or holding OK returns.

| Setting | What it does |
|---|---|
| Bluetooth | Headphones |

### Display

| Setting | What it does |
|---|---|
| Theme | Hi-fi, Paper, Ink, Auto and seven more. Turning previews each one, OK keeps it. See [Themes](themes.md) |
| Playing view | What Now Playing shows: From theme, Cover or Spectrum |
| Lock screen | Cover, Spectrum or Off |
| Brightness | Screen brightness |
| Screen timeout | How long before the screen goes off; it dims 5 seconds before |
| Reduce motion | No sliding or easing |
| Audiobooks | Shown or Hidden, in the Library menu and on Home |

### Sound

| Setting | What it does |
|---|---|
| Equalizer | Opens a list: Off, Retro, Bass, Heavy, Pop, Jazz, Unique, Custom, and the files in the card's `EQ` folder (see below). Also through Bluetooth; not in USB DAC mode |
| Volume levelling | Off, By song or By album. Evens out loudness between songs that carry ReplayGain tags; other songs play as they are. Run Rescan music once if you add tags later |
| On reconnect | Play on: music that paused because the headphones were unplugged or lost their Bluetooth connection goes on when the same kind of connection is back. Stay paused: it waits for you |
| Radio stations | Show, hide, move and add stations |

**Custom** has seven bands, from 63 Hz to 16 kHz. Press OK on one, turn to raise or lower it by up to 12 dB while you listen, and press OK again to keep it. "Set all to 0" starts over.

**An equalizer for your headphones**: make a folder called `EQ` on the card and put Equalizer APO text files in it, such as the ParametricEQ files from [AutoEq](https://github.com/jaakkopasanen/AutoEq) for thousands of headphones. Each file shows by its name. NeoDial reads up to 8 files with up to 10 filters each. If a file can't be used, a message says which line is the problem, and the equalizer stays as it was.

### Power

| Setting | What it does |
|---|---|
| Sleep timer | Off, 15, 30, 45, 60, 90 or 120 minutes, then pause. The volume goes down in the last minute |
| Auto off | Switches off after a while with nothing playing (never while playing or charging) |
| Battery % | On: the percentage shows beside the battery at the top of every screen |
| Battery | Charge level. At 10% the battery in the corner changes colour and "Battery low" shows for a moment, and again at 5%. When it is empty, the player saves your place, shows "Battery empty" and switches off |

### System

| Setting | What it does |
|---|---|
| Time and date | Opens the hour, minute, day, month and year. Press OK on one, turn to change it, press OK to set it. The player's clock chip keeps the time while it's off. If the chip doesn't answer, NeoDial says "Set until you turn it off". Syncing from a computer also sets the time |
| Clock | 24-hour or 12-hour time |
| USB mode | Storage or DAC: what plugging into a computer does, or the choice marked when it asks |
| Ask when connected | On: choose Storage, DAC or Charge only each time you plug in. Off: always use USB mode |
| Rescan music | Scans the card again after you change the music |
| About | The version |

## Supported files

FLAC, ALAC, MP3, AAC, Opus, Ogg Vorbis, QOA and WAV. Covers come from art embedded in the files, or a `cover`, `folder`, `front` or `albumart` JPEG or PNG next to the songs. A song without a cover shows a record in a colour picked for its album.

## Not there yet

- Balance.
- Hiding or reordering Home's sources.

## If something goes wrong

| What you see | What to do |
|---|---|
| "Update not installed" | The file isn't a NeoDial image for the Neo. Download it again and copy it again. |
| Covers are missing after an update | NeoDial 1.2.16 stores larger covers. Run Settings → System → Rescan music once. |
| The screen stays black, even on a charger | Unplug it and press the reset button (the pinhole between the USB-C port and the headphone jack) with a pin, then hold Power for 2 seconds. If a computer lists it as `2207:262d`, it is in recovery mode; the reset button leaves that too |
| The screen stays black after an update | Press the reset button (the pinhole between the USB-C port and the headphone jack) with a pin, then hold Power for 2 seconds |
| "Battery too low to update" | Charge the player to 20% or more, then connect it and eject it again. The update file stays where it is |
| The player doesn't start | Recovery mode: [Going back to the stock firmware](going-back-to-stock.md), which also covers writing NeoDial directly. |
| Something else | Open an issue with a photo of the screen and what you did just before. |
