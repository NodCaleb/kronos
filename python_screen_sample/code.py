import board
import displayio
import framebufferio
import rgbmatrix
from digitalio import DigitalInOut,Direction
import adafruit_display_text.label
from adafruit_bitmap_font import bitmap_font

bit_depth_value = 6
unit_width = 64
unit_height = 64
chain_width = 1
chain_height = 1
serpentine_value = True

width_value = unit_width*chain_width
height_value = unit_height*chain_height

displayio.release_displays()

R1 = DigitalInOut(board.GP2)
G1 = DigitalInOut(board.GP3)
B1 = DigitalInOut(board.GP4)
R2 = DigitalInOut(board.GP5)
G2 = DigitalInOut(board.GP8)
B2 = DigitalInOut(board.GP9)
CLK = DigitalInOut(board.GP11)
STB = DigitalInOut(board.GP12)
OE = DigitalInOut(board.GP13)

R1.direction = Direction.OUTPUT
G1.direction = Direction.OUTPUT
B1.direction = Direction.OUTPUT
R2.direction = Direction.OUTPUT
G2.direction = Direction.OUTPUT
B2.direction = Direction.OUTPUT
CLK.direction = Direction.OUTPUT
STB.direction = Direction.OUTPUT
OE.direction = Direction.OUTPUT

OE.value = True
STB.value = False
CLK.value = False

MaxLed = 64

c12 = [0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1]
c13 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0]

for l in range(0, MaxLed):
    y = l % 16
    R1.value = False
    G1.value = False
    B1.value = False
    R2.value = False
    G2.value = False
    B2.value = False

    if c12[y] == 1:
        R1.value = True
        G1.value = True
        B1.value = True
        R2.value = True
        G2.value = True
        B2.value = True
    if l > (MaxLed - 12):
        STB.value = True
    else:
        STB.value = False
    CLK.value = True
    # time.sleep(0.000002)
    CLK.value = False
STB.value = False
CLK.value = False

for l in range(0, MaxLed):
    y = l % 16
    R1.value = False
    G1.value = False
    B1.value = False
    R2.value = False
    G2.value = False
    B2.value = False

    if c13[y] == 1:
        R1.value = True
        G1.value = True
        B1.value = True
        R2.value = True
        G2.value = True
        B2.value = True
    if l > (MaxLed - 13):
        STB.value = True
    else:
        STB.value = False
    CLK.value = True
    # time.sleep(0.000002)
    CLK.value = False
STB.value = False
CLK.value = False

R1.deinit()
G1.deinit()
B1.deinit()
R2.deinit()
G2.deinit()
B2.deinit()
CLK.deinit()
STB.deinit()
OE.deinit()

matrix = rgbmatrix.RGBMatrix(
    width = width_value, height=height_value, bit_depth=bit_depth_value,
    rgb_pins = [board.GP2, board.GP3, board.GP4, board.GP5, board.GP8, board.GP9],
    addr_pins = [board.GP10, board.GP16, board.GP18, board.GP20, board.GP22],
    clock_pin = board.GP11, latch_pin=board.GP12, output_enable_pin=board.GP13,
    tile = chain_height, serpentine=serpentine_value,
    doublebuffer = True)

DISPLAY = framebufferio.FramebufferDisplay(matrix, auto_refresh=True,rotation=180)

class RGB_Api():

    def main_screen_image(self):
        BITMAP = displayio.OnDiskBitmap(open('main_screen.bmp', 'rb'))
        GROUP = displayio.Group()
        GROUP.append(displayio.TileGrid(
            BITMAP,
            pixel_shader=getattr(BITMAP, 'pixel_shader', displayio.ColorConverter()),
            width=1,
            height=1,
            tile_width=BITMAP.width,
            tile_height=BITMAP.height))

        DISPLAY.show(GROUP)
        DISPLAY.refresh()
        while True:
            pass

    def testing_design(self):

        GROUP = displayio.Group()

        font4x6 = bitmap_font.load_font("/fonts/4x6.bdf")
        font6x9 = bitmap_font.load_font("/fonts/6x9.bdf")
        font6x12 = bitmap_font.load_font("/fonts/6x12.bdf")
        font9x18B = bitmap_font.load_font("/fonts/9x18B.bdf")
        font10x20 = bitmap_font.load_font("/fonts/10x20.bdf")

        date = adafruit_display_text.label.Label(
            font6x12,
            color=0xFFFFFF,
            text="22.11.2026")
        date.x = 2
        date.y = 4
        GROUP.append(date)

        weekday = adafruit_display_text.label.Label(
            font6x9,
            color=0x00FFFF,
            text="ПТ")
        weekday.x = 51
        weekday.y = 14
        GROUP.append(weekday)

        time = adafruit_display_text.label.Label(
            font9x18B,
            color=0xFFFFFF,
            text="22:24")
        time.x = 1
        time.y = 18
        GROUP.append(time)

        seconds = adafruit_display_text.label.Label(
            font6x9,
            color=0x999999,
            text=":18")
        seconds.x = 45
        seconds.y = 22
        GROUP.append(seconds)

        line_bitmap = displayio.Bitmap(43, 1, 1)
        line_palette = displayio.Palette(1)
        line_palette[0] = 0x639BFF

        line = displayio.TileGrid(line_bitmap, pixel_shader=line_palette)
        line.x = 2
        line.y = 12
        GROUP.append(line)

        line_bitmap2 = displayio.Bitmap(60, 1, 1)
        line2 = displayio.TileGrid(line_bitmap2, pixel_shader=line_palette)
        line2.x = 2
        line2.y = 27
        GROUP.append(line2)

        temperature = adafruit_display_text.label.Label(
            font10x20,
            color=0xFFFFFF,
            text="+25°")
        temperature.x = 25
        temperature.y = 41
        GROUP.append(temperature)

        line_palette2 = displayio.Palette(1)
        line_palette2[0] = 0x696a6a
        line3 = displayio.TileGrid(line_bitmap2, pixel_shader=line_palette2)
        line3.x = 2
        line3.y = 55
        GROUP.append(line3)

        status = adafruit_display_text.label.Label(
            font4x6,
            color=0x666666,
            text="synced")
        status.x = 8
        status.y = 60
        GROUP.append(status)

        status_bitmap = displayio.OnDiskBitmap(open('/images/status_green.bmp', 'rb'))
        status_icon = displayio.TileGrid(
            status_bitmap,
            pixel_shader=status_bitmap.pixel_shader,
            x=2,
            y=58)
        GROUP.append(status_icon)

        weather_bitmap = displayio.OnDiskBitmap(open('/images/01n.bmp', 'rb'))
        weather_icon = displayio.TileGrid(
            weather_bitmap,
            pixel_shader=weather_bitmap.pixel_shader,
            x=1,
            y=30)
        GROUP.append(weather_icon)

        DISPLAY.show(GROUP)
        DISPLAY.refresh()
        while True:
            pass

if __name__ == '__main__':
    RGB = RGB_Api()
    # RGB.main_screen_image()
    RGB.testing_design()
