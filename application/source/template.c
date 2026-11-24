#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <gccore.h>
#include <wiiuse/wpad.h>
#include <aesndlib.h>
#include <gcmodplay.h>
#include <string.h>
#include <math.h>

#include "music_mod.h"

static void *xfb = NULL;
static GXRModeObj *rmode = NULL;
static MODPlay play;

//---------------------------------------------------------------------------------
int main(int argc, char **argv) {
//---------------------------------------------------------------------------------

	// Initialise the video system
	VIDEO_Init();

	// This function initialises the attached controllers
	WPAD_Init();

	// Initialise the audio subsystem
	AESND_Init();

	// Obtain the preferred video mode from the system
	// This will correspond to the settings in the Wii menu
	rmode = VIDEO_GetPreferredMode(NULL);

	// Allocate memory for the display in the uncached region
	xfb = MEM_K0_TO_K1(SYS_AllocateFramebuffer(rmode));

	// Initialise the console, required for printf
	console_init(xfb,0,16,rmode->fbWidth,rmode->xfbHeight,rmode->fbWidth*VI_DISPLAY_PIX_SZ);

	// Set up the video registers with the chosen mode
	VIDEO_Configure(rmode);

	// Tell the video hardware where our display memory is
	VIDEO_SetNextFramebuffer(xfb);

	// Make the display visible
	VIDEO_SetBlack(FALSE);

	// Flush the video register changes to the hardware
	VIDEO_Flush();

	// Wait for Video setup to complete
	VIDEO_WaitVSync();
	if(rmode->viTVMode&VI_NON_INTERLACE) VIDEO_WaitVSync();


	// The console understands VT terminal escape codes
	// This positions the cursor on row 2, column 0
	// we can use variables for this with format codes too
	// e.g. printf ("\x1b[%d;%dH", row, column );
	printf("\x1b[2;0H");

	// blue background
	//printf("\x1b[44;37m");
	printf("\x1b[40;37m");
	printf("\x1b[2J");

	MODPlay_Init(&play);
	MODPlay_SetMOD(&play,music_mod);
	MODPlay_SetVolume(&play,63,63);
	MODPlay_Start(&play);

	float A = 0, B = 0;
	float i, j;
	int k;
	float z[1760];
	char b[1760];
	float tz[1760];   // depth of nearest topping sample per cell
	char tc[1760];    // char of nearest topping sample per cell
	int bagel_mode = 1;
	int paused = 0;
	float zoom = 34.0f;
	for(;;) {
		WPAD_ScanPads();
		u32 pressed = WPAD_ButtonsDown(0);
		u32 held = WPAD_ButtonsHeld(0);
		if ( pressed & WPAD_BUTTON_HOME ) {
			exit(0);
		}
		if ( pressed & WPAD_BUTTON_A ) {
			bagel_mode = !bagel_mode;
		}
		if ( pressed & WPAD_BUTTON_B ) {
			paused = !paused;
		}
		if ( (held & WPAD_BUTTON_PLUS) && zoom < 48.0f ) {
			zoom += 0.5f;
		}
		if ( (held & WPAD_BUTTON_MINUS) && zoom > 16.0f ) {
			zoom -= 0.5f;
		}
		if ( held & WPAD_BUTTON_UP )    A -= 0.06f;
		if ( held & WPAD_BUTTON_DOWN )  A += 0.06f;
		if ( held & WPAD_BUTTON_LEFT )  B -= 0.06f;
		if ( held & WPAD_BUTTON_RIGHT ) B += 0.06f;
		memset(b,32,1760);
			memset(z,0,7040);
			memset(tz,0,sizeof(tz));
			float thickness = bagel_mode ? 1.35f : 2.0f;
			int ii, ji;
			// Topping spacing: rows every row_gap j-steps, one topping every
			// col_gap i-steps along a row. Bigger gaps = fewer toppings.
			int row_gap = bagel_mode ? 10 : 9;
			int col_gap = bagel_mode ? 32 : 22;
			for(j=0, ji=0; j < 6.28; j += 0.07, ji++) {
				int row = ji / row_gap;
				int shift = (row & 1) * (col_gap / 2);
				int on_row = (ji % row_gap) < 2;
				for(i=0, ii=0; i < 6.28; i += 0.02, ii++) {
					float c = sin(i);
					float d = cos(j);
					float e = sin(A);
					float f = sin(j);
					float g = cos(A);
					float h = d + thickness + (bagel_mode ? 0.08f * sin(5 * i + j) : 0.0f);
					float D = 1 / (c * h * e + f * g + 5);
					float l = cos(i);
					float m = cos(B);
					float n = sin(B);
					float t = c * h * g - f * e;
					int x = 40 + zoom * D * (l * h * m - t * n);
					int y= 12 + (zoom * 0.5f) * D * (l * h * n + t * m);
					int o = x + 80 * y;
					int N = 8 * ((f * e - c * d * g) * m - c * d * e - f * g - l * d * n);
					if(22 > y && y > 0 && x > 0 && 80 > x) {
						// Track toppings separately so a cell doesn't flip between
						// topping and dough depending on which sample is nearest.
						if (on_row && ((ii + shift) % col_gap) < 3 && D > tz[o]) {
							tz[o] = D;
							tc[o] = "o'+"[(row + (ii + shift) / col_gap) % 3];
						}
						if (D > z[o]) {
							z[o] = D;
							b[o] = ".,-~:;=!*#$@"[N > 0 ? N : 0];
						}
					}
				}
			}

		// Draw a topping if it sits on (or very near) the visible front surface.
		for(k = 0; k < 1760; k++) {
			if (tz[k] > 0 && tz[k] >= z[k] * 0.95f) b[k] = tc[k];
		}

		char out[1800];
		int pos = 0;
		for(k = 0; k < 1760; k++) {
			if (k % 80 == 0 && k > 0) out[pos++] = '\n';
			out[pos++] = b[k];
		}

		if (!paused) {
			A += 0.03f;
			B -= 0.02f;
		}

		VIDEO_WaitVSync();
		printf("\x1b[H");
		fwrite(out, 1, pos, stdout);

		printf("\x1b[44;37m.----------------------------------------------------------------------------.\x1b[40;37m\n");
		printf("\x1b[44;37m|  Wii Bagel v1.0                                     (Press HOME to quit.)  |\x1b[40;37m\n");
		printf("\x1b[44;37m|  Based on the original donut.c by Andy Sloane <andy@a1k0n.net>             |\x1b[40;37m\n");
		printf("\x1b[44;37m|  Ported (copied and made work) by jornmann <jornmann@duck.com>             |\x1b[40;37m\n");
		printf("\x1b[44;37m|  Edited (changed) by Bagel Studios <bagelstudios-official@proton.me>       |\x1b[40;37m\n");
		printf("\x1b[44;37m|  Music by Jogeir Liljedahl                                                 |\x1b[40;37m\n");
		printf("\x1b[44;37m'----------------------------------------------------------------------------'\x1b[40;37m");
		fflush(stdout);
	}

	return 0;
}
