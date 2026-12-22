# RetroAchievements

The game can earn the
[Breath of Fire II set on RetroAchievements](https://retroachievements.org/game/450) while you play, in **Casual** mode.

## What you need

- **The USA ROM**, `Breath of Fire II (USA).sfc` (MD5 `e1ff1ed4ad5dbdbe86774920dfb5e9d4`). It is the ROM this port is
  built on and one of those RetroAchievements links to the set.
- A [retroachievements.org](https://retroachievements.org) account.
- An internet connection while you play.

## Signing in

**In the Companion:** open the **RetroAchievements** page, type your user name and password, press **Sign in**.

**In the game** (for example when you start it from RecompLauncher): press Esc, choose **SIGN IN**, type your name,
press Enter, type your password, press Enter. With a controller, pick the letters on the screen: A types, B erases,
Start goes on to the password and then signs in.

Your password is sent once, over HTTPS, to retroachievements.org to get a sign-in token. It is never stored, shown or
logged. Only your user name and that token are kept, in `retroachievements.token` beside the game (or in
RecompLauncher's data folder). Treat that file like a password.

**Signing out:** **Sign out** on the Companion's page or **SIGN OUT** in the Esc menu. Both delete the token.

**Turning it off without signing out:** **Use RetroAchievements** in either place. Without a sign-in the game never
contacts RetroAchievements.

## What to expect

- **Casual mode only.** This port has save states and rewind, so there is no Hardcore mode.
- Unlocks are sent as they happen. If the connection drops, the game keeps trying while you play.
- No connection, a server error or a wrong password never stops the game.

## How it works

The game is native code, but its memory is laid out as on the Super Nintendo, which is what the set reads. The official
[rcheevos](https://github.com/RetroAchievements/rcheevos) library checks the set after every frame. Requests go out as
`BreathOfFireIIRecomp/<version> (Windows)` plus the rcheevos version. The Companion's sign-in sends
`BreathOfFire2Companion`.

## Checks done

- RetroAchievements' public lookup gives game 450 for this ROM. Game 2430 has the same title and is the Game Boy
  Advance version.
- Signing in from the game, a refused password, staying signed in at the next start and the requests sent were tested
  against a stand-in server.
- Not tested yet: unlocking an achievement on the real site.
