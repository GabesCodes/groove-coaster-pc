/**
 * @file
 * Reads the buttons held in each frame and writes which ones the port calls pressed, released and repeated.
 * `test_buttons.py` compares that with the original's buttons.
 */
#include "../../port/flow/buttons.hpp"
#include <cstdio>
#include <fcntl.h>
#include <io.h>
/** Reads one number per frame from the input, a bit for each button, and writes three numbers of the same kind. */
int main()
{
    _setmode(0, _O_BINARY);
    _setmode(1, _O_BINARY);
    ButtonStates s;
    for (unsigned bits; fread(&bits, 4, 1, stdin) == 1;) {
        s.feed(bits);
        const unsigned out[] = { s.pressed, s.released, s.repeated };
        fwrite(out, 4, 3, stdout);
    }
}
