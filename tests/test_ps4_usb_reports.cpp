#include "../Firmware/RP2040/src/USBDevice/DeviceDriver/PS4/PS4UsbReports.h"
#include "../Firmware/RP2040/src/Descriptors/PS4Usb.h"
#include <cassert>
#include <array>
#include <cstdint>
#include <cstring>
using namespace ps4_usb_reports;
int main() {
    std::array<uint8_t,64> out{};
    assert(feature(2,out.data(),64)==36);
    assert(out[0]==0xfe && out[1]==0xff);
    assert(feature(3,out.data(),64)==47);
    assert(out[3]==0xef && out[4]==0 && out[23]==0x0d && out[24]==0x84);
    assert(feature(0x12,out.data(),64)==15 && out[6]==8);
    assert(feature(0xa3,out.data(),64)==48 && out[0]=='J');
    assert(feature(3,out.data(),7)==7);
    assert(feature(0x7f,out.data(),64)==0);
    InputReport pad{};
    pad[0]=1; pad[1]=128; pad[7]=1;
    neutral_status(pad);
    assert(pad[23]==0x60 && pad[24]==0x20 && pad[30]==0x1b);
    assert(pad[35]==0x80 && pad[39]==0x80 && pad[7]==1);
    assert(input_payload(pad,1,out.data(),64)==63);
    assert(out[0]==128 && out[6]==1);
    assert(input_payload(pad,0,out.data(),64)==64 && out[0]==1);
    assert(input_payload(pad,2,out.data(),64)==0);
    // Verify the complete HID feature sizes match the code's response lengths.
    unsigned sizes[256]={}, count=0, bits=0, id=0;
    auto& desc=PS4Usb::REPORT_DESCRIPTORS;
    for(size_t i=0;i<sizeof(desc);) {
        const unsigned tag=desc[i++];
        unsigned size=tag&3; if(size==3) size=4;
        assert(i+size<=sizeof(desc));
        unsigned val=0;
        for(unsigned j=0;j<size;++j) val|=unsigned(desc[i++])<<(8*j);
        if(tag==0x85) id=val;
        if(tag==0x95) count=val;
        if(tag==0x75) bits=val;
        if(tag==0xb1) sizes[id]+=count*bits;
    }
    assert(sizes[2]==36*8 && sizes[3]==47*8);
    assert(sizes[0x12]==15*8 && sizes[0xa3]==48*8);
    assert(sizes[0xf0]==63*8 && sizes[0xf1]==63*8);
    assert(sizes[0xf2]==15*8 && sizes[0xf3]==7*8);
    return 0;
}