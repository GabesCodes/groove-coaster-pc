/**
 * @file
 * What the engine makes of the devices once a frame (`00455C80`). `decomp/tests/test_buttons.py` compares it with the
 * original.
 */
#pragma once
/**
 * The states of up to 32 buttons, one bit each.
 *
 * A held button repeats after 16 frames for the first time and then every 8.
 */
struct ButtonStates {
    unsigned held=0,               ///< Down in this frame.
        pressed=0,                 ///< Went down in this frame.
        released=0,                ///< Went up in this frame.
        repeated=0;                ///< Went down in this frame, or is held and repeats now.
    int left[32]{};                ///< Frames until a held button counts again, by bit.
    /**
     * Takes the devices of a new frame.
     * @param bits  What is down now.
     */
    void feed(unsigned bits){
        released=(held^bits)&~bits;
        pressed=(held^bits)&bits;
        held=bits;
        repeated=pressed;
        for(int i=0;i<32;++i){
            const unsigned bit=1u<<i;
            if(!(bits&bit))continue;
            if(pressed&bit)left[i]=16;
            else if(--left[i]<1){repeated|=bit;left[i]=8;}
        }
    }
};
