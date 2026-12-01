"""The Moonboy shell, in millimetres. The single source of truth.

Every number here was measured off the director's dimension drawing (2026-12-01), not eyeballed. The emulator's
picture of the console and the printable shell are both generated from this file, so the thing on screen and the
thing in your hands cannot drift apart -- which they had already done twice by the time this file was written.

Origin is the bottom-left corner of the front face, x to the right, y up, z out of the face towards the player.
Change a number here, run tools/gen_shell.py, and both outputs follow.
"""

W, H = 140.0, 72.0            # the whole front face
THICK = 2.4                   # front shell wall
DEPTH = 13.0                  # front shell depth, outer face to the mating lip
R_SM, R_BIG = 6.0, 22.0       # corner radii: three small, the bottom-right one swept

# --- screen -------------------------------------------------------------------------------------------------
SCR_C = (69.5, 40.4)          # centre of the screen window
SCR_WIN = (58.6, 44.2)        # the opening in the shell
SCR_ACTIVE = (57.6, 43.2)     # the LCD's lit area: 320 x 240 px at 0.18 mm
BEZEL = (60.6, 46.6)          # the recess the glass sits in, 1 mm wider all round
BEZEL_DEPTH = 1.2

# --- LED strip ----------------------------------------------------------------------------------------------
LED_C = (70.1, 8.8)           # centre of the light window, below the screen
LED_WIN = (58.6, 4.0)
LED_XS = (49.0, 63.0, 77.0, 91.0)     # four WS2812B-V6 on a 14 mm pitch
LED_PITCH = 14.0

# --- controls -----------------------------------------------------------------------------------------------
DPAD_C = (14.5, 46.6)
DPAD_SPAN = 20.0              # tip to tip
DPAD_WIDTH = 7.2              # the width of each arm
DPAD_CLEAR = 0.5              # gap around the moving part

# X, Y, A, B. The drawing puts the pair 1.7 mm under START, which no thumb can tell apart, so the whole
# cluster was dropped 3 mm and START lifted 0.8 mm (director's call, 2026-12-01).
BTN = {'X': (116.0, 47.7), 'Y': (126.2, 52.1), 'A': (121.1, 36.9), 'B': (131.2, 41.2)}
BTN_D = 8.5                   # button diameter
BTN_CLEAR = 0.5
PILL_R = 5.6                  # the housing each pair sits in
PILL_DEPTH = 0.8              # how far the housing is sunk into the face

START_C = (118.1, 65.2)
START_SIZE = (10.4, 4.0)
START_CLEAR = 0.4

# --- the rest -----------------------------------------------------------------------------------------------
# Six slanted slats. These were first taken from the bounding boxes of the drawn slats, which for a tilted
# shape are much wider than the shape itself: the cut width went in as 3.5 mm on a 3.45 mm pitch, the cuts
# overlapped, and the grille came out as one hole. Measured properly off the slat's own axis: 2.04 mm across,
# 9.13 mm tip to tip, leaning 14.7 degrees right going up. Rounded to leave 1.34 mm of material between slots,
# which is about three extrusion lines and prints.
SPK_C = (120.8, 11.9)
SPK_SLATS = 6
SPK_SLAT_W = 2.0              # the cut, measured across the slat, not across its bounding box
SPK_SLAT_L = 9.1              # tip to tip
SPK_PITCH = 3.45              # centre to centre, horizontally
SPK_TILT = 14.7               # degrees from vertical

LOGO_C = (16.5, 9.0)          # UV printed, not a cut
LOGO_W = 24.0

USB_C = (26.5 + 16.9) / 2     # y centre of the opening on the right edge
USB_SIZE = (9.6, 3.6)         # height on the face, depth into the edge

# Top edge, left to right: BOOT, RST, BAT_PWR, then the microSD slot.
EDGE_BTNS = ((74.0, 3.0), (80.0, 3.0), (86.0, 3.0))   # (x centre, width)
SD_SLOT = (95.0, 113.0)                               # x span of the card slot

# Posts to screw the back on. They must clear every opening in the face AND the flat patch the logo is UV
# printed onto -- the first pair sat on top of the logo. They also stay out of the antenna keep-out, since the
# screws are metal. gen_shell_stl.py checks all of that and refuses to write an STL if a post fouls anything.
POSTS = ((33.0, 8.0), (33.0, 66.0), (104.5, 8.0), (104.5, 64.0))
POST_R = 3.0                  # outer radius of the post
POST_HOLE_R = 1.05            # pilot hole for an M2 self-tapper
POST_CLEAR = 1.0              # how far a post must stay from any opening or from the logo

ANTENNA_KEEPOUT = 15.0        # from the left edge of the board: no battery, speaker or metal
