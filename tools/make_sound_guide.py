#!/usr/bin/env python3
"""Build Moonboy_sound_guide.pdf - how to make the console's sounds and music, for someone who has not done it before."""
import sys
from reportlab.lib import colors
from reportlab.lib.pagesizes import letter
from reportlab.lib.styles import getSampleStyleSheet, ParagraphStyle
from reportlab.lib.units import inch
from reportlab.platypus import (SimpleDocTemplate, Paragraph, Spacer, Table, TableStyle,
                                PageBreak, KeepTogether)

OUT = sys.argv[1] if len(sys.argv) > 1 else "Moonboy_sound_guide.pdf"
MINT, DARK, INK, MUTED = (colors.HexColor('#2E7D4F'), colors.HexColor('#12331F'),
                          colors.HexColor('#1b1d26'), colors.HexColor('#5a5f72'))
BAND, RULE = colors.HexColor('#E7F6E9'), colors.HexColor('#BFD9C4')

ss = getSampleStyleSheet()
TITLE = ParagraphStyle('T', parent=ss['Title'], fontName='Helvetica-Bold', fontSize=26, textColor=DARK,
                       alignment=0, spaceAfter=2, leading=30)
SUB   = ParagraphStyle('S', parent=ss['Normal'], fontSize=10.5, textColor=MUTED, spaceAfter=16, leading=15)
H1    = ParagraphStyle('H1', parent=ss['Normal'], fontName='Helvetica-Bold', fontSize=15, textColor=MINT,
                       spaceBefore=18, spaceAfter=7, leading=18)
H2    = ParagraphStyle('H2', parent=ss['Normal'], fontName='Helvetica-Bold', fontSize=11.5, textColor=DARK,
                       spaceBefore=11, spaceAfter=4, leading=14)
BODY  = ParagraphStyle('B', parent=ss['Normal'], fontSize=9.6, leading=14, textColor=INK, spaceAfter=7)
STEP  = ParagraphStyle('ST', parent=BODY, leftIndent=16, bulletIndent=4, spaceAfter=4)
CODE  = ParagraphStyle('C', parent=ss['Code'], fontSize=8.4, leading=11.6, textColor=DARK,
                       backColor=BAND, borderPadding=7, spaceBefore=5, spaceAfter=9, leftIndent=2)
NOTE  = ParagraphStyle('N', parent=BODY, backColor=BAND, borderPadding=8, borderColor=RULE, borderWidth=1,
                       spaceBefore=6, spaceAfter=10)
CELL  = ParagraphStyle('CE', parent=ss['Normal'], fontSize=8.4, leading=11, textColor=INK)
CELLB = ParagraphStyle('CB', parent=CELL, fontName='Helvetica-Bold')

def P(t, s=BODY): return Paragraph(t, s)
def step(n, t): return Paragraph(t, STEP, bulletText=str(n) + '.')
def bullet(t):  return Paragraph(t, STEP, bulletText='•')

def table(rows, widths, head=True):
    data = [[Paragraph(c, CELLB if (head and i == 0) else CELL) for c in row] for i, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if head else 0)
    style = [('VALIGN', (0,0), (-1,-1), 'TOP'),
             ('INNERGRID', (0,0), (-1,-1), 0.25, RULE),
             ('BOX', (0,0), (-1,-1), 0.7, RULE),
             ('LEFTPADDING', (0,0), (-1,-1), 5), ('RIGHTPADDING', (0,0), (-1,-1), 5),
             ('TOPPADDING', (0,0), (-1,-1), 4), ('BOTTOMPADDING', (0,0), (-1,-1), 4)]
    if head: style.append(('BACKGROUND', (0,0), (-1,0), BAND))
    t.setStyle(TableStyle(style))
    return t

doc = SimpleDocTemplate(OUT, pagesize=letter, leftMargin=0.62*inch, rightMargin=0.62*inch,
                        topMargin=0.55*inch, bottomMargin=0.55*inch,
                        title="Moonboy sound and music guide", author="Moonboy")
S = []

S += [P("Moonboy sound and music", TITLE),
      P("Everything the console makes noise with, and how to replace all of it. Written for someone who has "
        "never built a sample bank before. You need Audacity and nothing else.", SUB)]

S += [P("The one rule", H1),
      P("<b>This console is a sampler, not a chiptune machine.</b> It plays recordings of real instruments, "
        "twelve at a time, with envelopes \u2014 the SNES model, not the Game Boy one. Aim your bank there.", NOTE),
      P("<b>Every sound on the Moonboy comes from the console's own instrument bank.</b> A game cannot "
        "import an audio file, cannot synthesise a beep, cannot ship a WAV. It picks an instrument, a note, "
        "a volume and an effect, and the console plays it.", BODY),
      P("This is the same idea as the 50 palettes. Art is drawn in five greys and coloured at runtime; "
        "sound is written as notes and voiced at runtime. It means every game on the console sounds like it "
        "belongs to the console, and it means a game is tiny.", BODY),
      P("<b>So when you want a new sound, you are not changing a game. You are changing the bank</b> — "
        "the console itself. That is what this document is about. The bank that ships today is a placeholder: "
        "23 instruments generated from formulas by a script, with no recording in them from anywhere. "
        "It exists so the console makes noise. It is meant to be thrown away, and you are the one who "
        "throws it away.", NOTE)]

S += [P("The three layers", H1),
      table([["Layer", "What it is", "Where it lives", "Who edits it"],
             ["<b>The bank</b>", "The instruments themselves: actual recorded or synthesised sounds, one per "
              "instrument, with how they fade in and out.", "data/soundbank/ — WAV files plus a text "
              "file called bank.txt", "You, once. Every game then shares it."],
             ["<b>Sound effects</b>", "Short runs of notes on one instrument. A gunshot, a door, a pickup.",
              "sfx.txt inside each cart, or the Moon Studio editor's Sound tab", "Whoever makes the game"],
             ["<b>Music</b>", "Four lanes playing at once, each on its own instrument.",
              "music.txt inside each cart, or the Moon Studio editor's Music tab", "Whoever makes the game"]],
            [0.95*inch, 2.5*inch, 1.9*inch, 1.9*inch]),
      P("You only need Audacity for the first row. The other two are notes typed in a text file or clicked "
        "in the editor, and you can do those without ever opening an audio program.", BODY)]

S += [PageBreak(), P("Part 1 — Making a sound in Audacity", H1),
      P("The console plays 8-bit samples at 22050 Hz, twelve at once. <b>Aim at a SNES, not a Game Boy.</b> "
        "The Game Boy and Game Boy Color could not play samples at all \u2014 two square waves, one 4-bit "
        "wavetable and a noise channel. Bleeps. The Moonboy is a different machine entirely: it plays "
        "recordings of real instruments with envelopes, which is exactly what the SNES did.", BODY),
      table([["", "SNES", "Moonboy"],
             ["Voices at once", "8", "<b>12</b>"],
             ["Output rate", "32 kHz", "22.05 kHz"],
             ["Sample format", "4-bit BRR, decoded to 15-bit", "8-bit"],
             ["Envelopes", "ADSR per channel", "ADSR per instrument"],
             ["What it plays", "recorded instruments", "recorded instruments"]],
            [1.5*inch, 2.9*inch, 2.82*inch]),
      P("So you have <i>more</i> voices than a SNES and a somewhat lower rate. Think Chrono Trigger and "
        "Donkey Kong Country \u2014 real strings, real drums, real choirs, squeezed. Not chip bleeps. The "
        "Constitution says it outright: no beeps, no audio import, every sound is an instrument.", BODY),
      P("The limits still shape the sound, and that is fine \u2014 22 kHz rolls the top end off, and 8-bit "
        "adds a faint grain. That is the character. Aim at it rather than fighting it: a pristine 48 kHz "
        "recording will just get squashed into the same place anyway, and a slightly warm, slightly soft "
        "source will land better than a clinical one.", BODY),

      P("Recording or finding the raw sound", H2),
      P("Anything will do — a real instrument, your voice, a kitchen drawer, a free sample from the list "
        "further down. It does not need to be a good recording. It needs to be a <i>short</i> one.", BODY),

      P("Getting it into shape — do these in order", H2),
      step(1, "<b>Open it in Audacity.</b> File › Open."),
      step(2, "<b>Make it mono.</b> If you see two blue waveforms stacked, it is stereo. Tracks › Mix "
              "› Mix Stereo Down to Mono. The console has one speaker; stereo is wasted space."),
      step(3, "<b>Set the rate.</b> Bottom-left corner, the box called “Project Rate (Hz)”. "
              "Set it to <b>22050</b>. If it was higher, Audacity will resample on export."),
      step(4, "<b>Trim the silence.</b> Select the dead air at the start and press Delete. A sample that "
              "starts with 50 ms of nothing sounds late when the game plays it, every time."),
      step(5, "<b>Cut it short.</b> A single note, not a performance. <b>Three seconds is the hard ceiling</b> "
              "and most instruments want well under one. Select from where it stops being interesting to the "
              "end, and delete."),
      step(6, "<b>Fade the tail.</b> Select the last 10 ms or so and use Effect › Fading › Fade Out. "
              "A sample that stops mid-wave makes an audible click. (The build tool adds a very short fade "
              "if you forget, but doing it yourself sounds better.)"),
      step(7, "<b>Normalise.</b> Select All, then Effect › Volume and Compression › Normalize, "
              "peak amplitude <b>-1.0 dB</b>. Every sample should be about as loud as every other, or the "
              "quiet instruments vanish under the loud ones in a game."),
      step(8, "<b>Export.</b> File › Export Audio. Set <b>Format: WAV</b>, <b>Sample Rate: 22050</b>, "
              "<b>Encoding: Signed 16-bit PCM</b>, <b>Channels: Mono</b>. Save it into "
              "<font face='Courier'>data/soundbank/samples/</font> with a plain name like "
              "<font face='Courier'>zombie_groan.wav</font>."),

      P("Export 16-bit even though the console stores 8-bit. The build tool does the conversion and scales "
        "each sample so its loudest point is full volume, which sounds better than converting it yourself "
        "in Audacity.", NOTE),

      P("Which note is it?", H2),
      P("The console pitches a sample up and down to play other notes, so it has to know what note the "
        "recording already is. That is called the <b>root</b>. If you recorded a piano playing middle C, "
        "the root is C4. If you do not know, two ways to find out:", BODY),
      bullet("<b>Guess and listen.</b> Put <font face='Courier'>root=C4</font> in bank.txt, build, play a "
             "scale in the editor's Sound tab. If everything sounds a fifth too high, your guess was wrong "
             "by a fifth. Adjust and rebuild. This is faster than it sounds."),
      bullet("<b>Measure it.</b> In Audacity, select a steady part of the sound and use Analyze › Plot "
             "Spectrum. The leftmost tall spike is the pitch in Hz. 262 Hz is C4, 440 Hz is A4."),
      P("For drums, crashes, wind and anything with no pitch at all, the root does not matter much — "
        "set it to C4 and give the instrument one zone covering every key.", BODY),

      P("Looping, for sounds that must hold", H2),
      P("A flute held for four seconds cannot be a four-second recording — one sample cannot exceed three. "
        "Instead you record half a second and mark a <b>loop</b>: a start and end point inside the sample "
        "that the console repeats for as long as the note is held.", BODY),
      bullet("In Audacity, find a section in the steady middle of the sound. Note the start and end as "
             "<b>sample numbers</b> (change the toolbar's selection units from seconds to samples)."),
      bullet("Write them in bank.txt as <font face='Courier'>loop=4400-8800</font>."),
      bullet("Getting a loop that does not click takes patience. Both points should be at the same place in "
             "the waveform — both crossing zero going upward is the usual trick. Zoom right in."),
      bullet("Plucks, drums and bells should <b>not</b> loop. They ring out and stop. Use "
             "<font face='Courier'>loop=none</font>, or just leave it out.")]

S += [PageBreak(), P("Part 2 — bank.txt, line by line", H1),
      P("<font face='Courier'>data/soundbank/bank.txt</font> is a plain text file that says which WAV is "
        "which instrument. Open it in any text editor. A semicolon starts a comment.", BODY),
      Paragraph("bank \"My Moonboy bank\"<br/>"
                "license \"CC0 1.0 — public domain\"<br/>"
                "credit \"Piano and strings from VSCO 2 Community Edition (CC0)\"<br/>"
                "maxrate 22050<br/><br/>"
                "instrument 0 \"Soft Piano\" attack=0 decay=1500 sustain=0 release=160<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;zone C-1-B3 samples/piano_low.wav root=C3<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;zone C4-G9 samples/piano_high.wav root=C5<br/><br/>"
                "instrument 21 \"Drum Kit\" attack=0 decay=0 sustain=100 release=60 oneshot<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;zone C2-C2 samples/kick.wav<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;zone D2-D2 samples/snare.wav<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;zone F#2-F#2 samples/hihat.wav", CODE),

      P("The instrument line", H2),
      table([["Setting", "What it does", "Plain English"],
             ["attack", "Milliseconds to rise from nothing to full volume.",
              "0 for anything struck or plucked. 200-600 for strings and pads that swell in. Maximum 2128."],
             ["decay", "Milliseconds to fall from full volume to the sustain level.",
              "This is how a piano note dies away while you hold the key. 0 means it does not fall."],
             ["sustain", "The level it settles at, as a percent.",
              "100 = holds forever while the note is held (flute, organ). 0 = fades to silence (piano, bell)."],
             ["release", "Milliseconds to fade out after the note ends.",
              "Short (40-80) is abrupt and tight. Long (300+) rings on. This is the single biggest lever on "
              "how an instrument feels."],
             ["oneshot", "Present or absent.",
              "The sample always plays right to its end and ignores note length. Put this on drums and "
              "one-hit effects."]],
            [0.72*inch, 2.1*inch, 4.4*inch]),

      P("The zone lines", H2),
      P("A zone says “for these keys, use this WAV”. One zone covering every key is fine and is how "
        "most instruments should start. You add zones when stretching one recording too far starts sounding "
        "silly — a piano sample pitched down two octaves sounds like a cathedral.", BODY),
      table([["Part", "Meaning"],
             ["<font face='Courier'>zone C4-G9</font>", "Which keys this covers. Notes are C-1 up to G9; "
              "C4 is middle C. The console itself only plays C1 to D#6, so there is no point detailing above that."],
             ["<font face='Courier'>root=C5</font>", "What note the recording actually is. Leave it out and "
              "the tool reads it from the WAV if your editor wrote one in."],
             ["<font face='Courier'>loop=4400-8800</font>", "Sample numbers to repeat while the note is held. "
              "Or <font face='Courier'>loop=none</font>."],
             ["<font face='Courier'>tune=-14</font>", "Nudge the pitch in cents. 100 cents is one semitone. "
              "For when a recording is slightly flat."],
             ["<font face='Courier'>rate=11025</font>", "Store this sample at a lower rate to save space. "
              "Sounds worse, costs half. Good for noise and drums where nobody will notice."]],
            [1.6*inch, 5.62*inch])]

S += [PageBreak(), P("Part 3 — Building and hearing it", H1),
      P("From the project folder, one command:", BODY),
      Paragraph("python3 tools/make_soundbank.py build", CODE),
      P("That reads bank.txt and every WAV it mentions, and writes two files: "
        "<font face='Courier'>core/mb_soundbank.c</font> (the bank, compiled into the console and the "
        "emulator) and <font face='Courier'>docs/INSTRUMENTS.md</font> (the list, regenerated so it can "
        "never go stale). Then rebuild:", BODY),
      Paragraph("cmake --build build-linux<br/>"
                "# or on Windows, whatever you normally use to build", CODE),
      P("If something is wrong it will tell you which line of bank.txt and why. It refuses to write a broken "
        "bank rather than letting you find out on the hardware.", BODY),
      P("<b>Then hear it.</b> Open the Moon Studio editor, go to the Sound tab, pick your instrument number, "
        "click a few steps to set notes, press <b>Play it</b>. That runs through the console's real mixer, "
        "so what you hear is exactly what the hardware will do.", NOTE),

      P("The limits, all in one place", H1),
      P("The bank has a size budget because it lives in the console's flash alongside everything else. "
        "These are checked at build time, so you cannot accidentally exceed them.", BODY),
      P("<b>The bank budget is not a limit on how much music a game can have.</b> This catches everyone "
        "once, so it is worth being clear: the bank holds <i>instruments</i> \u2014 one recording of a piano "
        "note, one snare hit, one flute tone. Music is <i>notes</i>, which cost a few hundred bytes a "
        "pattern. A soundtrack of sixty-odd patterns is about 25 KB. You can have an hour of music. It is "
        "how a tracker works, and how a 4 MB SNES cartridge held forty minutes of score: store the "
        "instrument once, then play it at any pitch for any length.<br/><br/>"
        "The limit bites in exactly one place \u2014 a single sample cannot be longer than 3 seconds. So a "
        "long ambient drone is not a 30-second recording; it is a short piece of one, looped.", NOTE),
      table([["Limit", "Value", "What it means in practice"],
             ["Whole bank", "1536 KB", "The budget for <b>instrument samples</b>, all of them added together "
              "\u2014 not for music. Roughly 70 seconds of raw recording, and since one piano note is "
              "about half a second, twenty-odd instruments fit with room to spare."],
             ["One sample", "65535 frames", "Just under 3 seconds at 22050 Hz. Loop anything that must last "
              "longer."],
             ["Sample rate", "22050 Hz", "Higher is converted down. You can store individual samples lower "
              "with rate= to save room."],
             ["Bit depth", "8-bit", "Done for you on build. Export 16-bit WAVs and let the tool convert."],
             ["Channels", "Mono", "Always. Stereo is mixed down."],
             ["Instruments", "128 maximum", "23 today. Plenty of room."],
             ["Separate samples", "1023", "Across the whole bank."],
             ["Attack", "2128 ms maximum", "Anything slower than two seconds is not an attack, it is a fade."],
             ["Voices at once", "12", "Across 4 music lanes and sound effects. The thirteenth note steals the "
              "quietest voice."]],
            [1.15*inch, 1.0*inch, 5.07*inch])]

S += [PageBreak(), P("Part 4 \u2014 Where to get sounds you are allowed to use", H1),
      P("This matters more than it looks. The Moonboy is going out as an open project with a published "
        "build guide, so its bank will be copied and redistributed by strangers. A sample in it that is not "
        "genuinely free to redistribute is a problem for every one of them, not just you.", BODY),
      P("<b>Look for CC0 specifically.</b> CC0 means the author gave up their rights entirely \u2014 do "
        "anything, commercial included, no credit required. \u201cFree\u201d, \u201croyalty-free\u201d and "
        "\u201cfree for non-commercial use\u201d are all different things and none of them is CC0.", NOTE),

      P("Known-good places", H2),
      table([["Source", "Licence", "What is there"],
             ["<b>VSCO 2 Community Edition</b><br/>versilian-studios.com/vsco-community",
              "CC0", "About 3000 orchestral samples \u2014 strings, brass, woodwind, percussion \u2014 "
              "released as public domain. The single best starting point for an acoustic bank. Also "
              "mirrored on Freesound as ~70 packs."],
             ["<b>Versilian Community Sample Library (VCSL)</b><br/>github.com/sgossner/VCSL",
              "CC0", "A broader set from the same studio: everything in VSCO 2 CE plus many instruments "
              "that are not, including odd and folk ones."],
             ["<b>Freesound</b><br/>freesound.org", "Mixed \u2014 filter it",
              "Millions of field recordings and one-shots. <b>Use the licence filter and set it to CC0</b>; "
              "plenty on there is CC-BY or non-commercial. The licence is on every sound's page."],
             ["<b>University of Iowa Electronic Music Studios</b><br/>theremin.music.uiowa.edu",
              "CC0", "Careful single-note recordings of orchestral instruments across their full range. "
              "Exactly the shape you want for building zones."],
             ["<b>OpenGameArt</b><br/>opengameart.org", "Mixed \u2014 filter it",
              "Made for games. Filter to CC0. Good for interface blips and retro effects."],
             ["<b>Your own kitchen</b>", "Yours",
              "Seriously. A zombie groan is you, close to a phone microphone, pitched down. Nothing in the "
              "world is more royalty-free than a noise you made, and it will sound like your game and no "
              "one else's."]],
            [2.3*inch, 1.0*inch, 3.92*inch]),

      P("Record the licence as you go", H2),
      P("bank.txt has <font face='Courier'>license</font> and <font face='Courier'>credit</font> lines for "
        "exactly this. Fill them in <b>at the moment you add a sample</b>, not later, because later you will "
        "not remember where the hi-hat came from. Those lines end up in the generated "
        "docs/INSTRUMENTS.md, so the credit travels with the console.", BODY),
      Paragraph("license \"CC0 1.0 Universal (public domain)\"<br/>"
                "credit \"Strings, brass, woodwind: VSCO 2 Community Edition, Versilian Studios (CC0)\"<br/>"
                "credit \"Drums recorded by Gremlincode, 2026\"", CODE)]

S += [P("Part 5 \u2014 Starting from a SoundFont instead", H1),
      P("A SoundFont (.sf2) is a whole instrument set in one file, already looped and mapped across the "
        "keyboard. If you can find a CC0 one, it is far less work than building up from loose WAVs. The "
        "tool imports them:", BODY),
      Paragraph("# see what is inside one first<br/>"
                "python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank --list<br/><br/>"
                "# convert the whole thing into WAVs plus a bank.txt you can then edit<br/>"
                "python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank<br/><br/>"
                "# or pull out just the presets you want, into chosen instrument slots<br/>"
                "python3 tools/make_soundbank.py import-sf2 MYFONT.sf2 data/soundbank \\<br/>"
                "&nbsp;&nbsp;&nbsp;&nbsp;--map 0:0=0 0:48=12 128:0=21", CODE),
      P("That <font face='Courier'>--map</font> reads <i>bank:preset=instrument</i>. So "
        "<font face='Courier'>0:48=12</font> means \u201ctake preset 48 of bank 0, make it Moonboy "
        "instrument 12\u201d. Bank 128 is where SoundFonts keep drum kits.", BODY),
      P("Import writes WAVs and a bank.txt into the folder and then stops. <b>Nothing is final until you run "
        "build.</b> So you can import, open bank.txt, delete the twelve organs you will never use, rename "
        "things to what they actually are, shorten the samples that are too long, and only then build. "
        "Importing a General MIDI font wholesale will blow the 1536 KB budget immediately \u2014 that is "
        "expected, and the fix is deleting most of it.", NOTE)]

S += [PageBreak(), P("Part 6 — Writing sounds and music", H1),
      P("Once the bank is yours, this is the part a game actually uses. It is a text file, and it is "
        "deliberately simple enough to write by hand.", BODY),

      P("A sound effect", H2),
      Paragraph("sfx 3 inst=15 speed=2<br/>"
                "&nbsp;&nbsp;C5:12 A4:11 F4:9 D4:7:fadeout - - - -", CODE),
      table([["Part", "Meaning"],
             ["<font face='Courier'>sfx 3</font>", "Effect number 3. A game calls it with "
              "<font face='Courier'>sfx(3)</font>."],
             ["<font face='Courier'>inst=15</font>", "Which instrument of your bank."],
             ["<font face='Courier'>speed=2</font>", "Ticks per step. A tick is about 8.3 ms, so speed=2 is "
              "roughly 17 ms a step and speed=12 is about 100 ms. This is your tempo control."],
             ["<font face='Courier'>C5:12</font>", "Note C5 at volume 12 (out of 15)."],
             ["<font face='Courier'>:fadeout</font>", "An effect on that step. The choices are "
              "<i>slide, vibrato, drop, fadein, fadeout, tie</i>."],
             ["<font face='Courier'>-</font>", "A rest. Silence for one step."]],
            [1.5*inch, 5.72*inch]),
      P("That is the whole language. Notes run C1 to D#6, sharps only (write A#4, never Bb4), up to 32 steps "
        "per effect and 64 effects per cart.", BODY),

      P("What the effects actually do", H2),
      table([["Effect", "Sounds like"],
             ["slide", "Bends from the previous note to this one instead of jumping. Good for whoops and sirens."],
             ["vibrato", "Wobbles the pitch. Good for held notes, voices, flutes."],
             ["drop", "Pitch falls away sharply over the step. Good for impacts and failures."],
             ["fadein / fadeout", "Volume ramps up or down across the step."],
             ["tie", "Holds the previous note instead of restarting it. This is how you get long notes "
              "without retriggering the attack."]],
            [0.95*inch, 6.27*inch]),

      P("Music", H2),
      P("Four lanes play at once, each with its own instrument — so typically bass, drums, chords and "
        "melody. A pattern is up to 32 steps; a song is patterns chained together. Same note syntax.", BODY),
      P("<b>The easier route:</b> the Moon Studio editor's Music tab does this with clicking instead of typing, and its "
        "Sound tab will audition anything through the real mixer. The text format is still there underneath "
        "and still readable — the editor writes exactly this.", BODY),

      P("If something goes wrong", H1),
      table([["It does this", "It is probably this"],
             ["Clicks at the start or end of every note",
              "The sample does not start or end at a zero crossing. Add a 10 ms fade out at the end in "
              "Audacity, re-export, rebuild."],
             ["Clicks while a long note is held",
              "The loop points do not match. Zoom right in and move both to the same point in the waveform."],
             ["Plays at the wrong pitch, consistently",
              "The root is wrong. If it is exactly an octave out, your root is out by 12; a fifth out, by 7."],
             ["One instrument drowns the rest",
              "You skipped the Normalize step on the others. Normalize everything to -1.0 dB."],
             ["Build says the bank is too big",
              "1536 KB is the ceiling. Shorten samples, drop unused instruments, or put rate=11025 on "
              "anything noisy where nobody will hear the difference."],
             ["Build says a sample is too long",
              "3 seconds is the ceiling for one sample. Cut it and loop instead."],
             ["Notes cut off in a busy section",
              "More than 12 voices at once. The quietest gets stolen. Thin out the arrangement or shorten "
              "the release times."],
             ["Sounds right in the editor, wrong on hardware",
              "Nobody knows yet — the board has never been powered on. If you hear this, write down "
              "what differs; it is new information."]],
            [2.2*inch, 5.02*inch]),

      P("The short version", H1),
      P("<b>1.</b> Record or find a short mono sound. <b>2.</b> In Audacity: mono, 22050 Hz, trim, fade the "
        "tail, Normalize to -1.0 dB, export as 16-bit WAV into data/soundbank/samples/. <b>3.</b> Add an "
        "<font face='Courier'>instrument</font> and a <font face='Courier'>zone</font> line to bank.txt. "
        "<b>4.</b> Run <font face='Courier'>python3 tools/make_soundbank.py build</font> and rebuild. "
        "<b>5.</b> Open the Moon Studio editor's Sound tab and press Play it. <b>6.</b> Write down where the sample came "
        "from and its licence, in bank.txt, now rather than later.", NOTE)]

doc.build(S)
print("wrote %s" % OUT)
