#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "wiimote_ext.h"
#include "wiimote_proto.h"

int main(void) {
    wiimote_proto_t p;
    wiimote_proto_init(&p, WIIMOTE_EXT_WIIU_PRO, 0xff);
    uint8_t out[24] = {0};
    const uint8_t neutral[] = {0,8,0,8,0,8,0,8,0xff,0xff,0xcf};
    wiimote_ext_stream(&p.ext, out, 21);
    assert(memcmp(out, neutral, sizeof(neutral)) == 0);
    for (unsigned i = 11; i < 21; ++i) assert(out[i] == 0);
    uint8_t id[4], err = 0;
    assert(wiimote_ext_read(&p.ext, 0xa400fc, id, 4, &err) == 0);
    const uint8_t expected[] = {0xa4,0x20,0x01,0x20};
    assert(memcmp(id, expected, 4) == 0);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_LX, 0xc00);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_RX, 0x400);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_LY, 0x900);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_RY, 0x700);
    p.ext.classic_pressed = (1u << WIIMOTE_BUTTON_CLASSIC_L)
        | (1u << WIIMOTE_BUTTON_CLASSIC_A) | (1u << WIIMOTE_BUTTON_PRO_L3);
    wiimote_ext_stream(&p.ext, out, 21);
    const uint8_t pressed[] = {0,12,0,4,0,9,0,7,0xdf,0xef,0xcd};
    assert(memcmp(out, pressed, sizeof(pressed)) == 0);
    assert(wiimote_proto_build(&p, 0x34, out, sizeof(out)) == 23);
    assert(out[0] == 0xa1 && out[1] == 0x34);
    assert(memcmp(out + 4, pressed, sizeof(pressed)) == 0);
    assert(wiimote_proto_build(&p, 0x3d, out, sizeof(out)) == 23);
    assert(memcmp(out + 2, pressed, sizeof(pressed)) == 0);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_LX, -1);
    wiimote_proto_set_axis_raw(&p, WIIMOTE_AXIS_CLASSIC_RX, 5000);
    wiimote_ext_stream(&p.ext, out, 21);
    assert(out[0] == 0 && out[1] == 0 && out[2] == 0xff && out[3] == 0x0f);
    return 0;
}
