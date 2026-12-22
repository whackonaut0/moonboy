WHACKO WORLD
MOONBOY AND MOONBASE
GAME EDITOR ROADMAP

If you have any questions, or need further clarification, I implore you to ask me. I tried planning all of this to keep things within reason, tried keeping game mechanics focused on individual editors. This I a five year plan, I think this is doable. We develop one studio, one tool at a time and eventually we will have an entire software suite. We may choose to cut some of these editors, or possibly add, or even combine others. Please also notice that some of the editors we are currently working on will be renamed for branding purposes. (Whacko Philosophy: We take the time to make the castle walls now, and when everything is built we can live peacefully and happy within those walls.)

+ Moonboy and Moonbase will both have a suite of different game creators/editors, tools, and romhacking tools
+ Moonbase editors can be used on actual Moonbase machines, but Moonboy editors will not be usable on actual Moonboy devices. Moonboy editors will be usabl on Moonbase machines.
+ All game creators/editors will be capable of exporting games to Windows, Linux, Mac, and Moonbase.
+ All Moonboy game creators/editors will be capable of exporting games to all Moonbase machines, that is to say that all Moonboy games will be playable on Moonbase machines.
+ Moonbase games are not compatible with Moonboy devices (that would be like trying to play an N64 game on a Gameboy Color)
+ all romhacking suites will be capable of exporting games to Moonbase, but only Gameboy and Gameboy Color game romhacking suites will make games that will be compatible with Moonboy.
+ I am personally madly in love with anaglyph 3D, I have been since I was very young. All Moonbase editors will have anaglyph 3D features (optional for the dev).
+ Rather than having a universal studio that can make mediocre games in any genre, we are going to instead make editors for both consoles that make specific kinds of experiences. Different game genres will generally have different editors within our suites. (Whacko Philosophy: Not every single tool has to be a Swiss army knife.)
+ These editors all share the same philosophy: game development doesn't have to be gate kept behind hard to use engines and software.
Consoles/Systems

+ Moonboy - the spiritual sequel to the Gameboy Color, prequel to the Gameboy Advance, Moonboy is Whacko World's signature handheld. (built on the Waveshare ESP32-S3 2.8inch)
+ Moonbase - a personal computer/workstation capable of making its own games, as well as Moonboy games. (built for many different machines, but officially built around the Raspberry Pi 5)
+ Moonpal - a watch capable of telling the time, setting an alarm, taking notes, and tracking events via a touch calendar, but it is also a virtual pet similar to tomagotchi/giga pet/digivice. (built on the ESP32-S3-Touch-LCD-1.46)

(Whacko Philosophy: Moonboy and Moonbase should feel like a sanctuary away from the toxicity of the internet, a creative sandbox that prioritizes creativity, a loving and creative safe space, the mystery of an alternate timeline where Nintendo never existed, Whacko World did.)

Moonboy Editors

+ Questboy - A top-down game creator for Moonboy, used to make RPG's, action RPG's, monster taming/creature collector RPG's (like pokemon and digimon), rigue likes, and strategy games (advance war) everything and anything top down game related is here. This editor has a small section dedicated to platforming mechanics, just in case anyone wants to make Link's Awakening-like platforming levels in between their top down levels
+ Jumpboy - This is Moonboy's platformer game creator flagship. Mario-likes, Sonic the Hedgehog-likes, Megaman-likes, Metroidvanias, infinite runners, Worms, Lemmings-- anything that you can think of that would require extensive platforming is here.
+ Pinboy - A pinball game creator, and a pinball fan's paradise- everything needed to make dynamic pinball machines is here. It can import sprites, sprite sheets, or gif files and plug them right into the pinball engine. This studio also gives developers the means to take advantage of the screen' gyroscope features for tilting, or even being the whole mechanic of the game.
+ Dungeonboy - a pseudo 3D dungeon crawling game maker. This will likely be a fork of questboy because it shares many of the same DNA as what an RPG editor would have, but dungeonboy focuses more on pseudo 3D/first person dungeon sprites, dynamic character portraits, etc. than top down mechanics.
+ Fightboy - a game creator capable of making fighting games or streets of Rage/OPENBOR/beat-um-up kind of games. This is for Moonboy so obviously sprites would have to be crunched.
Moonbase Editors

+ SoulSphere - (formally "Soulsphere" - we capitalized the second "S" in the title as a branding change decision) Doom/Strife-like game creator. This is already mostly built, but needs a lot of polish and some updating. (We need to have a conversation about online multiplayer gaming on Moonbase, because SoulSphere has multiplayer capabilities already)
+ NotEnoughMana - (NEM) formally "Warbox" - old school RTS/Diablo/Baldur's Gate-like game creator. We are already working on this, but it still needs a lot of work. .glb model import capable, but can also use individual sprites for units, sprite sheets for units, or devs can even import .gif files for each sprite's aimations- we will make it extremely easy to use and very versatile. (Whacko Philosophy: People are less likely to use vibe coding if tools to make the games are a lot easier to use. Robot made tools, human made experiences.)
+ MerlinScroll - a fork of Soulsphere, this is a full 3D RPG engine and game creator. It is essentially capable of making Morrowind Type games, big open fantasy worlds reminiscent of 2000s era 3D computer RPG's. Easy to use, works with .glb files, making everything very visual for the player. This will essentially be an elevated version of soulsphere focused on other stuff.
+ Fighboy DX - a Moonbase version of the Moonboy editor, probably a fork. It allows devs to make fighting games with a lot less limitations. This would be Moonbase's equivalent of the MUGEN engine, except a lot easier to use, and not nearly as absolutely broken like MUGEN can be (unbalanced fighters) remember that this engine would have Streets of Rage/OPENBOR like capabilities as well. .glb model import capable
+ ClickingBooks - Moonbase's point-and-click adventure game creator (simlar to Adventure Game Studio but much, much easier to use and a lot more powerful) .glb model import capable. (A possible Moonboy exporter, depending on fidelity of the game made? Let's discuss it when the time comes.)
+ Moonpal Studio - Moonpal virtual pet creator, exports custom pal/pet to Moonpal devices
Retro System Editors

+ RedVoid- (formally "Redboy") virtual boy (and vb color) game creator. I want Moonbase to be big on anaglyph 3D because it's so incredibly cool. RedVoid games will not port to Moonboy, because anaglyph 3D is too expensive on Moonboy and not really worth the effort given the size of the screen.
+ SuperDragon - SNES game creator, forked from redvoid. (all virtual boy specific features are gutted, remaining code is targeted towards SNES architecture, exports rom patch, .sfc rom file, and to Moonbase. SuperDragon games won't be playable on Moonboy.
Romhacking Suites

+ Helix - pokemon polished crystal romhacking suite, exports a rom patch file, a .gbc rom, as well as exports a game package (cart) to both Moonboy and Moonbase. Note: Gameboy and Gameboy Color games "ported" to Moonboy and Moonbase have a special Gameboy (or Gameboy Color) splash screen letting the player know what system the game was initially intended for. Remember that Gameboy and Gameboy Color games running on Moonboy will have their colors changed to (as close as is possible) match Moonboy palettes.
+ Magicant - an Earthbound romhacking suite, exports a rom patch file, a .sfc rom, as well as exports a game cart to Moonbase. (We will not focus on running SNES games on Moonboy, at least not at this time) Note: SNES games "ported" to Moonboy and Moonbase have a special Super Nintendo splash screen letting the player know what system the game was initially intended for. (Not sure on Moonbase color palettes yet, that is something we still need to discuss.)
