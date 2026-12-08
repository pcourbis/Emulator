#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <X11/Xlib.h>
#include <X11/Xft/Xft.h>
#include "db.h"
#include "interface.h"

extern unsigned long int Registre_IN, Registre_OUT;

extern unsigned char Interrupt_Pending, Interrupts_OK, Interrupt_Wakeup, Processing_Interrupt;
extern unsigned int InterruptClass;
extern int keyout[], keyin[];

void InitAnnShapes();
void PlcDrawCenteredString();
GC mygc;
Font myfont;
XFontStruct *myfontstruct = NULL;

/* Antialiased font used when zooming (NULL : core font myfontstruct) */
XftFont *myxftfont = NULL;
XftDraw *myxftdraw = NULL;
XftColor myxftcolor;

int ControlIconified = 0;

/* Display magnification factor, set by the --zoom option (1 = no zoom).
   It may be a decimal value : every on-screen size below is expressed in
   unzoomed pixels and scaled through ZOOM(), which rounds to the nearest
   pixel. Derived sizes are built from these rounded values, so the layout
   stays consistent. */
double Zoom = 1.0;

#define ZOOM(v)			((int)((v)*Zoom + 0.5))

/* The calculator window uses an integer zoom : Zoom rounded to the nearest
   integer, or less if the window would not fit on the screen (see
   SetCalcZoom). Every pixel of the LCD is then drawn as a square of
   CalcZoom x CalcZoom screen pixels (1 at x1, 4 at x2, 9 at x3). The
   control window (disassembly, buttons, registers) uses the decimal Zoom. */
int CalcZoom = 1;

#define HZOOM(v)		((v)*CalcZoom)

/* The font is shared by the control window and the calculator keys : it
   must fit in the smaller of the two zoomed character cells */
#define FONTCELL(v)		(ZOOM(v) < HZOOM(v) ? ZOOM(v) : HZOOM(v))

#define LCDWIDTH		131		/* LCD size, in calculator pixels */
#define LCDHEIGTH		64

#define TOPGAP			HZOOM(20)
#define BOTTOMGAP		HZOOM(20)
#define ANNWIDTH		HZOOM(LCDWIDTH)
#define	ANNHEIGTH		HZOOM(10)
#define SCREENWIDTH		ANNWIDTH
#define SCREENHEIGTH	HZOOM(LCDHEIGTH)
#define SCRBOTGAT		HZOOM(20)
#define KBDVSTART		(TOPGAP+ANNHEIGTH+SCREENHEIGTH+SCRBOTGAT)

#define DISPLAYW		SCREENWIDTH
#define DISPLAYH		(ANNHEIGTH+SCREENHEIGTH)

#define SCREENHMRGN		HZOOM(20)
#define MAINWINDOWWIDTH	(2*SCREENHMRGN+SCREENWIDTH)

#define STDKEYWIDTH		HZOOM(18)
#define KEYHEIGHT		HZOOM(10)
#define KEYHGAP			HZOOM(5)
#define KEYVGAP			HZOOM(5)

#define BORDERWIDTH		HZOOM(10)
#define BORDERHEIGTH	HZOOM(10)

#define KBDWIDTH		(6*STDKEYWIDTH+5*KEYHGAP)
#define KBDHMRGN		((MAINWINDOWWIDTH-KBDWIDTH)/2)
#define ENTERWIDTH		(2*STDKEYWIDTH+KEYHGAP)
#define BIGKEYWIDTH		((KBDWIDTH-STDKEYWIDTH-4*KEYHGAP)/4)

#define KBDHEIGHT		(9*KEYHEIGHT+8*KEYVGAP)

#define FIRSTBKGAP		(KBDWIDTH-STDKEYWIDTH-4*BIGKEYWIDTH-3*KEYHGAP);

#define MAINWINDOWHEIGHT	(KBDVSTART+	KBDHEIGHT+BOTTOMGAP)

#define BORDER			HZOOM(1)	/* border in the calculator window */
#define CBORDER			ZOOM(1)		/* border in the control window */

Display *mydisplay;
unsigned long black, white;

Window PlcCreateKey(w, x, y, width, height)
Window w;
int x, y;
int width, height;
{
	Window win;
	win = XCreateSimpleWindow(mydisplay, w, 
							   x, y, width, height,
							   BORDER,
							   black,
							   white);
	return win;
}

Window PlcCreateBigKey(w, x, y)
Window w;
int x, y;
{
	return PlcCreateKey(w, x, y, BIGKEYWIDTH, KEYHEIGHT);
}

Window PlcCreateStdKey(w, x, y)
Window w;
int x, y;
{
	return PlcCreateKey(w, x, y, STDKEYWIDTH, KEYHEIGHT);
}

Window PlcCreateEnterKey(w, x, y)
Window w;
int x, y;
{
	return PlcCreateKey(w, x, y, ENTERWIDTH, KEYHEIGHT);
}

Window hp48;
	Window hp48Display;
		Window AnnunciatorsScreen;
		Window GraphicScreen;
	Window Keyboard;
		Window keys[9][6];

int keyheigth[9][6], keywidth[9][6];

char *KeyTexts[9][6] =
{
	{ "A", "B", "C", "D", "E",   "F"  },
	{ "G", "H", "I", "J", "K",   "L"  },
	{ "M", "N", "O", "P", "Q",   "R"  },
	{ "S", "T", "U", "V", "W",   "X"  },
	{ "ENTER",  "Y", "Z", "DEL", "<-" },
	{ "a",   "7",   "8",   "9",   "/" },
	{ "<",   "4",   "5",   "6",   "*" },
	{ ">",   "1",   "2",   "3",   "-" },
	{ "ON",  "0",   ".",   "SPC", "+" }
};

void RedrawKeyText(i, j)
int i, j;
{
	if(keys[i][j] != 0)
	{
		PlcDrawCenteredString(mydisplay, keys[i][j], mygc, keywidth[i][j],
								keyheigth[i][j], KeyTexts[i][j]);
	}
}

#define DESASSWIDTH		ZOOM(600)
#define DESASSNLINE		12
#define LINECWIDTH		80 /* a regler ! */
#define DESASSLINEHEIGTH	ZOOM(10)
#define DESASSHEIGTH	(DESASSNLINE*DESASSLINEHEIGTH)
#define DESASSHMRG		ZOOM(20)
#define DESASSVMARGIN	ZOOM(20)
#define CONTROLWIDTH	(DESASSHMRG*2+DESASSWIDTH)

int keypushed[9][6];

void PlcCreateKeyboard(w)
Window w;
{
	int i, j;
	int x, y;

	for(i=0;i<9;++i) for(j=0;j<6;++j) keypushed[i][j] = -1;

	Keyboard = XCreateSimpleWindow(mydisplay, w, KBDHMRGN, KBDVSTART,
								   KBDWIDTH+2*BORDER, KBDHEIGHT+2*BORDER,
								   0, black,
								   white);

	XMapWindow(mydisplay, Keyboard);

	y = 0;

	for(i=0;i<4;++i)
	{
		x = 0;
		for(j=0;j<6;++j)
		{
			keys[i][j] = PlcCreateStdKey(Keyboard, x, y);
			XSelectInput(mydisplay, keys[i][j], ButtonPressMask);
			XMapWindow(mydisplay, keys[i][j]);
			keypushed[i][j] = 0;
			x += STDKEYWIDTH + KEYHGAP;

			keyheigth[i][j] = KEYHEIGHT; 
			keywidth[i][j]  = STDKEYWIDTH;
		}
		y += KEYHEIGHT + KEYVGAP;
	}
	x = 0;
	keys[4][0] = PlcCreateEnterKey(Keyboard, x, y);
	XSelectInput(mydisplay, keys[4][0], ButtonPressMask);
	XMapWindow(mydisplay, keys[4][0]);
	keypushed[4][0] = 0;
	x += ENTERWIDTH + KEYHGAP;
	keyheigth[4][0] = KEYHEIGHT; 
	keywidth[4][0]  = ENTERWIDTH;
	for(i=1;i<5; ++i)
	{
		keys[4][i] = PlcCreateStdKey(Keyboard, x, y);
		XSelectInput(mydisplay, keys[4][i], ButtonPressMask);
		XMapWindow(mydisplay, keys[4][i]);
		keypushed[4][i] = 0;
		x += STDKEYWIDTH + KEYHGAP;
		keyheigth[4][i] = KEYHEIGHT; 
		keywidth[4][i]  = STDKEYWIDTH;	/* same size as the window above */
	}

	y += KEYHEIGHT + KEYVGAP;

	for(i=5;i<9;++i)
	{
		x = 0;
		keys[i][0] = PlcCreateStdKey(Keyboard, x, y);
		XSelectInput(mydisplay, keys[i][0], ButtonPressMask);
		XMapWindow(mydisplay, keys[i][0]);
		keyheigth[i][0] = KEYHEIGHT; 
		keywidth[i][0]  = STDKEYWIDTH;
		keypushed[i][0] = 0;
		x += STDKEYWIDTH + FIRSTBKGAP;

		for(j=1; j<5; ++ j)
		{
			keys[i][j] = PlcCreateBigKey(Keyboard, x, y);
			XSelectInput(mydisplay, keys[i][j], ButtonPressMask);
			XMapWindow(mydisplay, keys[i][j]);
			keypushed[i][j] = 0;
			x += BIGKEYWIDTH  + KEYHGAP;
			keyheigth[i][j] = KEYHEIGHT; 
			keywidth[i][j]  = BIGKEYWIDTH;
		}

		 y += KEYHEIGHT + KEYVGAP;
	}
}

#define COMMANDSSTART	(DESASSVMARGIN*2+DESASSHEIGTH)
#define COMMANDHEIGTH	ZOOM(20)
#define COMMANDHMRG		ZOOM(20)
#ifdef WORK_IN_MEMORY
#define COMMANDN		7
#else
#define COMMANDN		6
#endif
#define COMMANDBTN		((DESASSWIDTH-(COMMANDN-1)*COMMANDHMRG)/COMMANDN)


#define TEXTSTART		(COMMANDSSTART+COMMANDHEIGTH+DESASSVMARGIN)

#define BOXWIDTH		ZOOM(6)
#define BOXHEIGTH		ZOOM(6)
#define BOXHMRG			ZOOM(5)
#define TEXTWIDTH		(DESASSWIDTH-BOXWIDTH-BOXHMRG)
#define BOXVMRG			(((TEXTHEIGTH-BOXHEIGTH) / 2)-ZOOM(3))
#define TEXTHEIGTH		DESASSLINEHEIGTH
#define TEXTNLINES		CONTROL_NLINES
#define ALLTEXTHEIGTH	(TEXTHEIGTH*TEXTNLINES)
#define TEXTLINECWIDTH  (LINECWIDTH-5)


#define ALLTEXTSWIDTH	TEXTWIDTH

#define BOTTOMMRG		ZOOM(20)


#define CONTROLHEIGTH	(TEXTSTART + ALLTEXTHEIGTH + BOTTOMMRG /* +... */ )


Window Control;
	Window Desass;
		Window DesassLines[DESASSNLINE];
	Window Buttons[COMMANDN];
	Window AllTexts;
		Window Boxes[TEXTNLINES];
		Window TextLines[TEXTNLINES];

char desasslinestext[DESASSNLINE][1000];
unsigned char DrawBoxes[TEXTNLINES];
char textlinestext[TEXTNLINES][1000];

char ButtonTxt[10][100];
char *OriginalButtonText[COMMANDN] =
{
	"Step", "Run", "Break", "Update DSP", "Quit", "Wakeup",
#ifdef WORK_IN_MEMORY
	"Dump"
#endif
};

/* Baseline that vertically centers a text line of the current font in a
   window of the given height (computed from the real font metrics, so it
   suits every font chosen by the zoom) */
static int TextBaseline(int height)
{
	int ascent, descent;

	if(myxftfont != NULL)
	{
		ascent  = myxftfont->ascent;
		descent = myxftfont->descent;
	}
	else
	{
		ascent  = myfontstruct->ascent;
		descent = myfontstruct->descent;
	}

	return (height - (ascent + descent)) / 2 + ascent;
}

/* Draw a Latin-1 string with the current font (antialiased if possible).
   The window is expected to have been cleared beforehand. */
static void PlcDrawString(Window win, int x, int y, char *txt)
{
	if(myxftfont != NULL)
	{
		XftDrawChange(myxftdraw, win);
		XftDrawString8(myxftdraw, &myxftcolor, myxftfont, x, y,
						(const FcChar8 *)txt, strlen(txt));
	}
	else
	{
		XSetFunction(mydisplay, mygc, GXset);
		XDrawImageString(mydisplay, win, mygc, x, y, txt, strlen(txt));
	}
}

/* Deferred drawing (used while running) : the texts are only updated in
   memory, and drawn by FlushDeferredDrawing(). Drawing every instruction
   was the main cost of a run. */
int DeferDrawing = 0;
static int DesassChanged = 0;
static unsigned char TextChanged[TEXTNLINES];

void WriteDesassText()
{
	int i;

	if(DeferDrawing)
	{
		DesassChanged = 1;
		return;
	}
	DesassChanged = 0;

	if(ControlIconified==1) return;

	for(i=0; i<DESASSNLINE; ++i)
	{
		XClearWindow(mydisplay, DesassLines[i]);
		PlcDrawString(DesassLines[i], 0, TextBaseline(DESASSLINEHEIGTH),
						desasslinestext[i]);
	}
}

void DrawTextText(i)
int i;
{
	if(DeferDrawing)
	{
		TextChanged[i] = 1;
		return;
	}
	TextChanged[i] = 0;

	if(ControlIconified==1) return;

	XClearWindow(mydisplay, TextLines[i]);
	PlcDrawString(TextLines[i], 0, TextBaseline(TEXTHEIGTH), textlinestext[i]);
}

void RefreshTextText()
{
	int i;
	for(i=0;i<TEXTNLINES; ++i)
	{
		DrawTextText(i);
	}
}

/* Draw what changed while drawing was deferred */
void FlushDeferredDrawing()
{
	int i, saved = DeferDrawing;

	DeferDrawing = 0;
	if(DesassChanged) WriteDesassText();
	for(i=0; i<TEXTNLINES; ++i)
	{
		if(TextChanged[i]) DrawTextText(i);
	}
	DeferDrawing = saved;
	XFlush(mydisplay);
}

void PlcDrawCenteredString(dsp, win, gc, width, heigth, txt)
Display *dsp;
Window win;
GC gc;
int width, heigth;
char *txt;
{
	int dir, asc, desc;
	XCharStruct infos;
	int w, h;
	int mh, mv;
	int sh, sv;

	if(myxftfont != NULL)
	{
		XGlyphInfo g;

		XftTextExtents8(dsp, myxftfont, (const FcChar8 *)txt, strlen(txt), &g);
		/* horizontally : centered ink (g.x : origin relative to the ink);
		   vertically : font metrics, so that every label shares the same
		   baseline whatever its letters (descenders...) */
		sh = (width - g.width) / 2 + g.x;
		sv = TextBaseline(heigth);
		XftDrawChange(myxftdraw, win);
		XftDrawString8(myxftdraw, &myxftcolor, myxftfont, sh, sv,
						(const FcChar8 *)txt, strlen(txt));
		return;
	}

	XQueryTextExtents(dsp, myfont, txt, strlen(txt), &dir, &asc, &desc, &infos);

	w = infos.rbearing;
	h = infos.ascent;
	mh = (width-w)/2;
	mv = (heigth-h)/2;
	sh = mh;
	sv = mv+h;

	XDrawImageString(dsp, win, gc, sh, sv, txt, strlen(txt));
}

void RefreshButton(i)
int i;
{
	XClearWindow(mydisplay, Buttons[i]);
	XSetFunction(mydisplay, mygc, GXset);
	PlcDrawCenteredString(mydisplay, Buttons[i], mygc, COMMANDBTN,
				COMMANDHEIGTH,ButtonTxt[i]);
}

void RefreshButtons()
{
	int i;

	for(i=0; i<COMMANDN; ++i)
	{
		RefreshButton(i);
	} 
}

void PushTextIntoLineTextBuffer(txt)
char *txt;
{
	int n=0;
	int i, c, l, m, pos;

	i = l = 0;
	n=1;
	while((c=txt[i++])!='\0')
	{
		if(c=='\n')
		{
			++n;
			l = 0;
		} else
		{
			++l;
			if(l>LINECWIDTH)
			{
				++n;
				l = 0;
			}
		}
	}

	/* n = nbr line to push ; if there are more lines than the window
	   can hold, only the last DESASSNLINE ones are kept (m starts < 0) */

	m = DESASSNLINE-n;
	if(n > DESASSNLINE) n = DESASSNLINE;

	for(i=0; i<DESASSNLINE-n; ++i)
	{
		strcpy(desasslinestext[i], desasslinestext[i+n]);
	}

	/* scroll done, do push text */

	i = l = 0;
	pos = 0;
	while((c=txt[i++])!='\0')
	{
		if(c=='\n')
		{
			if(m>=0) desasslinestext[m][pos] = '\0';
			++m;
			pos = 0;
			l = 0;
		}
		else
		{
			if(m>=0) desasslinestext[m][pos] = c;
			++pos;
			++l;
			if(l>LINECWIDTH)
			{
				if(m>=0) desasslinestext[m][pos] = '\0';
				++m;
				pos = 0;
				l = 0;
			}
		}
	}
	if(m>=0) desasslinestext[m][pos] = '\0';
		
	WriteDesassText();
}

void WriteTextIntoTextWidgets(n, txt)
int n;
char *txt;
{
	size_t l;

	if(n<0 || n>=TEXTNLINES) return;
	if(strncmp(txt, textlinestext[n], TEXTLINECWIDTH)==0) return;

	/* keep at most TEXTLINECWIDTH characters (truncation is intended) */
	l = strlen(txt);
	if(l > TEXTLINECWIDTH) l = TEXTLINECWIDTH;
	memcpy(textlinestext[n], txt, l);
	textlinestext[n][l] = '\0';

	DrawTextText(n);
}

void InitDrawBoxes()
{
	int i;

	for(i=0; i<TEXTNLINES; ++i)
	{
		DrawBoxes[i] = 0;
	}


	DrawBoxes[REGISTERS_PC] = 1;
	DrawBoxes[REGISTERS_CYCLES] = 1;
	DrawBoxes[REGISTERS_D0] = 1;
	DrawBoxes[REGISTERS_D1] = 1;
	DrawBoxes[REGISTERS_A] = 1;
	DrawBoxes[REGISTERS_B] = 1;
	DrawBoxes[REGISTERS_C] = 1;
	DrawBoxes[REGISTERS_D] = 1;
	DrawBoxes[REGISTERS_R0] = 1;
	DrawBoxes[REGISTERS_R1] = 1;
	DrawBoxes[REGISTERS_R2] = 1;
	DrawBoxes[REGISTERS_R3] = 1;
	DrawBoxes[REGISTERS_R4] = 1;
	DrawBoxes[REGISTERS_RSTK7] = 1;
	DrawBoxes[REGISTERS_RSTK6] = 1;
	DrawBoxes[REGISTERS_RSTK5] = 1;
	DrawBoxes[REGISTERS_RSTK4] = 1;
	DrawBoxes[REGISTERS_RSTK3] = 1;
	DrawBoxes[REGISTERS_RSTK2] = 1;
	DrawBoxes[REGISTERS_RSTK1] = 1;
	DrawBoxes[REGISTERS_RSTK0] = 1;
	DrawBoxes[REGISTERS_OUTPUT] = 1;
	DrawBoxes[REGISTERS_INPUT] = 1;
	DrawBoxes[REGISTERS_CARRY] = 1;
	DrawBoxes[REGISTERS_P] = 1;
	DrawBoxes[REGISTERS_HST] = 1;
	DrawBoxes[REGISTERS_STATUS] = 1;
	DrawBoxes[REGISTERS_MODE] = 1;
	DrawBoxes[REGISTERS_INTER] = 1;
	DrawBoxes[REGISTERS_M0] = 1;
	DrawBoxes[REGISTERS_M1] = 1;
	DrawBoxes[REGISTERS_M2] = 1;
	DrawBoxes[REGISTERS_M3] = 1;
	DrawBoxes[REGISTERS_M4] = 1;
	DrawBoxes[REGISTERS_M5] = 1;
}

void PlcCreateControlWindow()
{
	int i;

	Control = XCreateSimpleWindow(mydisplay, DefaultRootWindow(mydisplay),
		0, 0, CONTROLWIDTH, CONTROLHEIGTH, CBORDER, black, white);

	Desass = XCreateSimpleWindow(mydisplay, Control,
		DESASSHMRG, DESASSVMARGIN, DESASSWIDTH, DESASSHEIGTH, 0, black, white);

	XSelectInput(mydisplay, Desass, KeyPressMask);

	XMapWindow(mydisplay, Desass);

	for(i=0;i<DESASSNLINE;++i)
	{
		DesassLines[i] = XCreateSimpleWindow(mydisplay, Desass,
				0, i*DESASSLINEHEIGTH, DESASSWIDTH, DESASSLINEHEIGTH,
				0, black, white);

		XMapWindow(mydisplay, DesassLines[i]);
		XSelectInput(mydisplay, DesassLines[i], KeyPressMask);

		strcpy(desasslinestext[i], "");
	}

	for(i=0;i<COMMANDN;++i)
	{
		Buttons[i] = XCreateSimpleWindow(mydisplay, Control, 
						DESASSHMRG+i*(COMMANDBTN+COMMANDHMRG), COMMANDSSTART,
						COMMANDBTN, COMMANDHEIGTH, CBORDER, black, white);

		XMapWindow(mydisplay, Buttons[i]);
		XMapWindow(mydisplay, Buttons[i]);
		XSelectInput(mydisplay, Buttons[i], KeyPressMask|ButtonPressMask);

		strcpy(ButtonTxt[i], OriginalButtonText[i]);
	}


				

	AllTexts = XCreateSimpleWindow(mydisplay, Control,
		DESASSHMRG, TEXTSTART, ALLTEXTSWIDTH,
		ALLTEXTHEIGTH, 0, black, white);

	XMapWindow(mydisplay, AllTexts);

	XSelectInput(mydisplay, AllTexts, KeyPressMask);

	InitDrawBoxes();

	for(i=0;i<TEXTNLINES;++i)
	{
		if(DrawBoxes[i])
		{
			Boxes[i] = XCreateSimpleWindow(mydisplay, AllTexts,
					0, i*TEXTHEIGTH+BOXVMRG, BOXWIDTH, BOXHEIGTH,
					CBORDER, black, white);

			XMapWindow(mydisplay, Boxes[i]);

			XSelectInput(mydisplay, Boxes[i], ButtonPressMask);

			TextLines[i] = XCreateSimpleWindow(mydisplay, AllTexts,
				BOXWIDTH+BOXHMRG, i*TEXTHEIGTH, TEXTWIDTH, TEXTHEIGTH,
				0, black, white);
		}
		else
		{
			TextLines[i] = XCreateSimpleWindow(mydisplay, AllTexts,
					0, i*TEXTHEIGTH, TEXTWIDTH+BOXWIDTH+BOXHMRG, TEXTHEIGTH,
					0, black, white);
		}

		XMapWindow(mydisplay, TextLines[i]);
		XSelectInput(mydisplay, TextLines[i], KeyPressMask);

		strcpy(textlinestext[i], "");
	}

	XSelectInput(mydisplay, Control, KeyPressMask | ExposureMask |
									 StructureNotifyMask);

	XMapRaised(mydisplay, Control);
}

char *title = "48 emulator-V2.2";

#define HP48BORDER		5		/* border of the calculator top-level window */

/* Part of the screen the windows may use : the rest is left for the window
   manager decorations (title bars) and the task bar. */
#define SCREEN_USABLE_WIDTH		0.98
#define SCREEN_USABLE_HEIGTH	0.92

/* Does the calculator window fit on a sw x sh screen with the zoom cz ?
   Its sizes are proportional to CalcZoom, so they are computed at
   CalcZoom = 1 and scaled (cz may be a decimal value here). */
static int CalcFits(double cz, int sw, int sh)
{
	int saved = CalcZoom;
	int w, h;

	CalcZoom = 1;
	w = MAINWINDOWWIDTH;
	h = MAINWINDOWHEIGHT;
	CalcZoom = saved;

	return w*cz + 2*HP48BORDER <= (int)(sw * SCREEN_USABLE_WIDTH) &&
		   h*cz + 2*HP48BORDER <= (int)(sh * SCREEN_USABLE_HEIGTH);
}

/* Integer zoom of the calculator window : Zoom rounded to the nearest
   integer, decreased (down to 1) while the window does not fit on the
   screen. */
static void SetCalcZoom(int sw, int sh)
{
	CalcZoom = (int)(Zoom + 0.5);
	if(CalcZoom < 1) CalcZoom = 1;

	while(CalcZoom > 1 && !CalcFits(CalcZoom, sw, sh)) --CalcZoom;

	if((double)CalcZoom != Zoom)
	{
		fprintf(stderr, "Calculator window : zoom x%d\n", CalcZoom);
	}
}

/* Do both top-level windows, at the current Zoom, fit on a sw x sh screen ?
   (the calculator window is tested at the decimal Zoom : SetCalcZoom
   then chooses an integer zoom that fits) */
static int WindowsFit(int sw, int sh)
{
	int uw = (int)(sw * SCREEN_USABLE_WIDTH);
	int uh = (int)(sh * SCREEN_USABLE_HEIGTH);

	if(CONTROLWIDTH + 2*CBORDER > uw || CONTROLHEIGTH + 2*CBORDER > uh)
		return 0;

	if(!CalcFits(Zoom, sw, sh))
		return 0;

	return 1;
}

/* Biggest zoom in [ZOOM_MIN, ZOOM_MAX], by steps of 0.01, at which both
   windows fit on a sw x sh screen. Returns 0 if they don't fit even at
   ZOOM_MIN. */
double BestZoomForScreen(int sw, int sh)
{
	double saved = Zoom;
	double best = 0.0;
	int k;

	for(k = (int)(ZOOM_MAX*100 + 0.5); k >= (int)(ZOOM_MIN*100 + 0.5); --k)
	{
		Zoom = k / 100.0;
		if(WindowsFit(sw, sh))
		{
			best = Zoom;
			break;
		}
	}

	Zoom = saved;
	return best;
}

/* Set Zoom to the biggest value that fits on a sw x sh screen, and report
   it ("name" is only used in the message). */
void ApplyBestZoom(char *name, int sw, int sh)
{
	double z;

	z = BestZoomForScreen(sw, sh);

	if(z <= 0)
	{
		fprintf(stderr, "Warning : the windows don't fit on a %dx%d screen"
				" even without zoom\n", sw, sh);
		Zoom = ZOOM_MIN;
	}
	else
	{
		Zoom = z;
		fprintf(stderr, "Screen %s (%dx%d) : zoom x%g\n", name, sw, sh, Zoom);
	}
}

/* Set by "--max-zoom auto" : the zoom is computed from the real screen size
   once the display is opened. */
int ZoomAuto = 0;

#define BASEFONT		"6x10"	/* font used without zoom */
#define BASEFONTPIXELS	10		/* its pixel size */
#define XLFDFIELDS		15		/* "" + the 14 fields of an XLFD name */

/* Split an XLFD font name ("-foundry-family-weight-slant-setwidth-style-
   pixels-points-resx-resy-spacing-avgwidth-registry-encoding") on its '-'.
   Field 0 is the empty string before the leading '-', the pixel size is
   field 7. Returns the number of fields found. */
static int XlfdSplit(const char *name, char *buf, size_t size, char *fields[XLFDFIELDS])
{
	int n = 0;
	char *p;

	if(strlen(name) >= size) return 0;
	strcpy(buf, name);

	p = buf;
	fields[n++] = p;
	while(*p != '\0' && n < XLFDFIELDS)
	{
		if(*p == '-')
		{
			*p = '\0';
			fields[n++] = p+1;
		}
		++p;
	}
	return n;
}

/* Font categories, from the most to the least wanted. Core X fonts are
   drawn without anti-aliasing : bitmap fonts designed for the screen look
   sharp, while outline (scalable) fonts look thin and jagged, so they are
   only used when no bitmap font comes close to the wanted size. */
#define TIER_PREFERRED	0	/* bitmap, family in PreferredFamilies */
#define TIER_BITMAP		1	/* other bitmap fonts (courier...) */
#define TIER_SCALABLE	2	/* outline fonts, instantiated at the exact size */
#define NTIERS			3

/* A bitmap font is good enough if it is at least this fraction of the
   wanted size (otherwise the next category is tried) */
#define FONT_MIN_RATIO	0.75

/* Screen bitmap families, best first (at equal size, the first one wins) */
static const char *PreferredFamilies[] =
{
	"terminus",
	"fixed",
	NULL
};

static int FamilyRank(const char *family)
{
	int i;

	for(i=0; PreferredFamilies[i] != NULL; ++i)
	{
		if(strcasecmp(family, PreferredFamilies[i]) == 0) return i;
	}
	return -1;
}

/* Load a fixed-width font whose size matches the zoom factor (target size :
   BASEFONTPIXELS*Zoom pixels, never exceeded). The categories above are
   tried in order; in each one the biggest font wins. Falls back to the
   biggest bitmap font found, then to BASEFONT. */
static XFontStruct *LoadZoomedFont()
{
	static const char *patterns[] =
	{
		"-*-*-medium-r-normal--*-*-*-*-c-*-iso8859-1",
		"-*-*-medium-r-normal--*-*-*-*-m-*-iso8859-1",
		NULL
	};
	char **list;
	int count, i, p, n, px, target, tier, rank, t;
	char buf[300], candidate[300];
	char best[NTIERS][300];
	int bestpx[NTIERS], bestrank[NTIERS];
	char *f[XLFDFIELDS];
	char *chosen = NULL;
	XFontStruct *fs;

	target = FONTCELL(BASEFONTPIXELS);

	if(target <= BASEFONTPIXELS) return XLoadQueryFont(mydisplay, BASEFONT);

	for(t=0; t<NTIERS; ++t)
	{
		bestpx[t] = 0;
		bestrank[t] = 0;
		best[t][0] = '\0';
	}

	for(p=0; patterns[p] != NULL; ++p)
	{
		list = XListFonts(mydisplay, patterns[p], 10000, &count);
		if(list == NULL) continue;

		for(i=0; i<count; ++i)
		{
			n = XlfdSplit(list[i], buf, sizeof(buf), f);
			if(n != XLFDFIELDS) continue;

			px = atoi(f[7]);
			rank = FamilyRank(f[2]);

			if(px == 0)
			{
				tier = TIER_SCALABLE;
				px = target;
				snprintf(candidate, sizeof(candidate),
					"-%s-%s-%s-%s-%s-%s-%d-*-*-*-%s-*-%s-%s",
					f[1], f[2], f[3], f[4], f[5], f[6], target,
					f[11], f[13], f[14]);
			}
			else
			{
				if(px > target) continue;
				tier = (rank >= 0) ? TIER_PREFERRED : TIER_BITMAP;
				snprintf(candidate, sizeof(candidate), "%s", list[i]);
			}

			if(px > bestpx[tier] ||
			   (px == bestpx[tier] && tier == TIER_PREFERRED && rank < bestrank[tier]))
			{
				bestpx[tier] = px;
				bestrank[tier] = rank;
				strcpy(best[tier], candidate);
			}
		}
		XFreeFontNames(list);
	}

	/* first category whose best font is close enough to the target */
	for(t=0; t<NTIERS && chosen == NULL; ++t)
	{
		if(bestpx[t] > BASEFONTPIXELS && bestpx[t] >= FONT_MIN_RATIO * target)
		{
			chosen = best[t];
		}
	}

	/* otherwise, the biggest bitmap font, even if rather small */
	if(chosen == NULL)
	{
		t = (bestpx[TIER_PREFERRED] >= bestpx[TIER_BITMAP]) ?
				TIER_PREFERRED : TIER_BITMAP;
		if(bestpx[t] > BASEFONTPIXELS) chosen = best[t];
	}

	if(chosen != NULL)
	{
		fs = XLoadQueryFont(mydisplay, chosen);
		if(fs != NULL)
		{
			fprintf(stderr, "Zoom x%g : using font %s\n", Zoom, chosen);
			return fs;
		}
	}

	fprintf(stderr, "Zoom x%g : no bigger fixed font found, using %s\n",
			Zoom, BASEFONT);
	return XLoadQueryFont(mydisplay, BASEFONT);
}


/* Antialiased (Xft) monospace families, best first */
static const char *XftFamilies[] =
{
	"Liberation Mono",
	"DejaVu Sans Mono",
	"Source Code Pro",
	NULL
};

/* Width of a character cell of BASEFONT */
#define BASEFONTWIDTH	6

/* Open an antialiased font for the current zoom : the biggest pixel size
   whose line height and character width fit in the zoomed BASEFONT cell.
   Returns NULL without zoom (BASEFONT is sharper at that size) or if none
   of XftFamilies is installed. */
static XftFont *LoadXftFont(int screen)
{
	int f, px, cellh, cellw;
	char name[100];
	XftFont *font;
	FcChar8 *family;

	cellh = FONTCELL(BASEFONTPIXELS);
	cellw = FONTCELL(BASEFONTWIDTH);

	if(cellh <= BASEFONTPIXELS) return NULL;

	for(f=0; XftFamilies[f] != NULL; ++f)
	{
		for(px=cellh; px>BASEFONTPIXELS; --px)
		{
			snprintf(name, sizeof(name), "%s:pixelsize=%d:antialias=true",
					XftFamilies[f], px);
			font = XftFontOpenName(mydisplay, screen, name);
			if(font == NULL) break;

			/* fontconfig always returns something : check the family */
			if(FcPatternGetString(font->pattern, FC_FAMILY, 0, &family)
					!= FcResultMatch ||
			   strcasecmp((char *)family, XftFamilies[f]) != 0)
			{
				XftFontClose(mydisplay, font);
				break;
			}

			if(font->ascent + font->descent <= cellh &&
			   font->max_advance_width <= cellw)
			{
				fprintf(stderr, "Zoom x%g : using font %s (antialiased)\n",
						Zoom, name);
				return font;
			}
			XftFontClose(mydisplay, font);
		}
	}
	return NULL;
}

/* Text color for Xft : the same as the foreground pixel of mygc */
static void AllocXftColor(int screen, unsigned long pixel)
{
	XColor c;
	XRenderColor rc;

	c.pixel = pixel;
	XQueryColor(mydisplay, DefaultColormap(mydisplay, screen), &c);
	rc.red = c.red;
	rc.green = c.green;
	rc.blue = c.blue;
	rc.alpha = 0xffff;
	XftColorAllocValue(mydisplay, DefaultVisual(mydisplay, screen),
			DefaultColormap(mydisplay, screen), &rc, &myxftcolor);
}

void CreateWindows(argc, argv)
int argc;
char **argv;
{
	XSizeHints myhint;
	int myscreen;

	mydisplay = XOpenDisplay("");

	if(mydisplay == NULL)
	{
		fprintf(stderr, "unable to open display...\n");
		exit(1);
	}

	myscreen = DefaultScreen(mydisplay);

	if(ZoomAuto)
	{
		ApplyBestZoom("auto", DisplayWidth(mydisplay, myscreen),
							  DisplayHeight(mydisplay, myscreen));
	}
	SetCalcZoom(DisplayWidth(mydisplay, myscreen),
				   DisplayHeight(mydisplay, myscreen));

	black = WhitePixel(mydisplay, myscreen);
	white = BlackPixel(mydisplay, myscreen);
	/*
	white = WhitePixel(mydisplay, myscreen);
	black = BlackPixel(mydisplay, myscreen);
	*/

	myhint.x = 200; myhint.y = 300;
	myhint.width=MAINWINDOWWIDTH; myhint.height = MAINWINDOWHEIGHT;
	myhint.flags = PPosition;

	hp48 = XCreateSimpleWindow(mydisplay, DefaultRootWindow(mydisplay),
		myhint.x, myhint.y, myhint.width, myhint.height,  HP48BORDER,
		black, white);

	mygc = XCreateGC(mydisplay, hp48, 0, 0);
	myxftfont = LoadXftFont(myscreen);
	if(myxftfont != NULL)
	{
		myxftdraw = XftDrawCreate(mydisplay, hp48,
				DefaultVisual(mydisplay, myscreen),
				DefaultColormap(mydisplay, myscreen));
		AllocXftColor(myscreen, black);
	}
	else
	{
		myfontstruct = LoadZoomedFont();
		if(myfontstruct == NULL)
		{
			fprintf(stderr, "unable to load font %s...\n", BASEFONT);
			exit(1);
		}
		myfont = myfontstruct->fid;
		XSetFont(mydisplay, mygc, myfont);
	}
	XSetBackground(mydisplay, mygc, white);
	XSetForeground(mydisplay, mygc, black);

	hp48Display = XCreateSimpleWindow(mydisplay, hp48, SCREENHMRGN, TOPGAP,
			DISPLAYW, DISPLAYH, BORDER, black, white);

	XMapWindow(mydisplay, hp48Display);

	AnnunciatorsScreen = XCreateSimpleWindow(mydisplay, hp48Display, 
			0, 0, ANNWIDTH, ANNHEIGTH, 0, black, white);

	XMapWindow(mydisplay, AnnunciatorsScreen);

	GraphicScreen = XCreateSimpleWindow(mydisplay, hp48Display,
			0, ANNHEIGTH, SCREENWIDTH, SCREENHEIGTH, 0, black, white);

	XMapWindow(mydisplay, GraphicScreen);

	PlcCreateKeyboard(hp48);

	XSetStandardProperties(mydisplay, hp48, title, title, None, argv,
		argc, &myhint);

	XSelectInput(mydisplay, hp48, KeyPressMask | ExposureMask);

	XMapRaised(mydisplay, hp48);

	PlcCreateControlWindow();

	InitAnnShapes();

	ClearGraphicScreen();
}

Bool ChooseAll(dsp, evt, args)
Display *dsp;
XEvent *evt;
char *args;
{
	return True;
}

void DisplayScreen();
void DisplayAnnunciators();

int keymask[49];

int KeyWinToNumber(l, c)
int l, c;
{
    if(l<0 || l>8 || c<0 || c> 5) return -1;

    if(l<4) return l*6+c;

    if(c>4) return -1;

    return 24 + (l-4)*5+c;
}

void RedrawKey(i, j)
int i, j;
{
	if(keys[i][j] != 0)
	{
		XClearWindow(mydisplay, keys[i][j]);
		RedrawKeyText(i, j);
		if(keypushed[i][j])
		{
			XSetFunction(mydisplay, mygc, GXxor);
			XFillRectangle(mydisplay, keys[i][j], mygc,
						0, 0, keywidth[i][j], keyheigth[i][j]);
		}

	}
}
void RedrawKeys()
{
	int i, j;

	for(i=0;i<9;++i)
		for(j=0;j<6;++j)
		{
			RedrawKey(i, j);
		}
}


void TreatKey(key)
Window key;
{
	int i, j;
	int kn;

// FIXME : find a way to automagically release key (but the [ON] key) when RTI is raised

	for(i=0;i<9;++i)
	{
		for(j=0;j<6;++j)
		{
			if(key == keys[i][j])
			{
				kn = KeyWinToNumber(i, j);
				keymask[kn] = (keymask[kn]==0);
				keypushed[i][j] =(keypushed[i][j]==0);
				RedrawKey(i, j);

				if(keypushed[i][j])
				{
					Interrupt_Wakeup |= 1;

					if(Interrupts_OK && Processing_Interrupt == 0)
					{
						Interrupt_Pending |= 1;
						InterruptClass |= INTERRUPTION_KEYBOARD;
					}

				}

				return;
			}
		}
	}
}

#ifdef AUTORELEASE_KEYS
void AutoreleaseKeys()
{
	int i, j;
	int kn;

// FIXME : find a way to automagically release key (but the [ON] key) when RTI is raised

	for(i=0;i<9;++i)
	{
		for(j=0;j<6;++j)
		{
			if ( i == 8 && j == 0 ) continue; // NOT FOR THE ON KEY

			if ( keypushed[i][j] == 1 )
			{
				keypushed[i][j] = 0;
				kn = KeyWinToNumber(i, j);
				if(kn >= 0) keymask[kn] = 0;
				RedrawKey(i, j);
			}
		}
	}
}
#endif


extern unsigned long int Registre_PC;
extern void DisplayState();

int getaddr(char *txt, unsigned long int *v, char *def);

void TreatBox(box)
Window box;
{
	unsigned long int v;
	char buffer[100];

	if(box == Boxes[REGISTERS_PC])
	{
		DisplayState();
		sprintf(buffer, "%05lX", Registre_PC);
		if(getaddr("Jump to address : ", &v, buffer)==0)
		{
			return;
		}
		Registre_PC=v;
		DisplayState();
		sprintf(buffer, "\n--> Jump to %05lX\n", Registre_PC);
		PushTextIntoLineTextBuffer(buffer);
		return;
	}

	if(box == Boxes[REGISTERS_CYCLES])
	{
		return;
	}

	if(box == Boxes[REGISTERS_D0])
	{
		return;
	}

	if(box == Boxes[REGISTERS_D1])
	{
		return;
	}

	if(box == Boxes[REGISTERS_A])
	{
		return;
	}

	if(box == Boxes[REGISTERS_B])
	{
		return;
	}

	if(box == Boxes[REGISTERS_C])
	{
		return;
	}

	if(box == Boxes[REGISTERS_D])
	{
		return;
	}

	if(box == Boxes[REGISTERS_R0])
	{
		return;
	}

	if(box == Boxes[REGISTERS_R1])
	{
		return;
	}

	if(box == Boxes[REGISTERS_R2])
	{
		return;
	}

	if(box == Boxes[REGISTERS_R3])
	{
		return;
	}

	if(box == Boxes[REGISTERS_R4])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK7])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK6])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK5])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK4])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK3])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK2])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK1])
	{
		return;
	}

	if(box == Boxes[REGISTERS_RSTK0])
	{
		return;
	}

	if(box == Boxes[REGISTERS_OUTPUT])
	{
		return;
	}

	if(box == Boxes[REGISTERS_INPUT])
	{
		return;
	}

	if(box == Boxes[REGISTERS_CARRY])
	{
		return;
	}

	if(box == Boxes[REGISTERS_P])
	{
		return;
	}

	if(box == Boxes[REGISTERS_HST])
	{
		return;
	}

	if(box == Boxes[REGISTERS_STATUS])
	{
		return;
	}

	if(box == Boxes[REGISTERS_MODE])
	{
		return;
	}

	if(box == Boxes[REGISTERS_INTER])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M0])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M1])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M2])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M3])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M4])
	{
		return;
	}

	if(box == Boxes[REGISTERS_M5])
	{
		return;
	}
}

extern int WhichMode;
extern int goon;
extern int breakf;
extern unsigned long int breaka;

void DisplayScreen();

void TreatButton(btn)
Window btn;
{
	if(btn == Buttons[BUTTON_STEP])
	{
		if(WhichMode == 's')
		{
			goon = 1;
		}
		else
		{
			WhichMode = 's';
			strcpy(ButtonTxt[BUTTON_STEP], "Step");
			RefreshButton(BUTTON_STEP);
		}
		return;
	}

	if(btn == Buttons[BUTTON_RUN])
	{
		if(WhichMode == 's')
		{
			WhichMode = 'r';
			strcpy(ButtonTxt[BUTTON_STEP], "Stop");
			RefreshButton(BUTTON_STEP);
		}
		return;
	}

	if(btn == Buttons[BUTTON_BREAK])
	{
		unsigned long int v;
		char buffer[100];

		if(breakf==1)
		{
			breakf = 0;
			WriteTextIntoTextWidgets(STATUS_BREAK, "");
			strcpy(ButtonTxt[BUTTON_BREAK], "Break");
			RefreshButton(BUTTON_BREAK);
			return;
		}

		if(getaddr("Set breakpoint : ", &v, "")==0)
		{
			return;
		}
		breaka = v;
		breakf = (breaka<0x100000);

		if(breakf)
		{
			sprintf(buffer, "Breakpoint at %05lX", breaka);
			WriteTextIntoTextWidgets(STATUS_BREAK, buffer);
			strcpy(ButtonTxt[BUTTON_BREAK], "Clr Brk");
			RefreshButton(BUTTON_BREAK);
			return;
		}
		else
		{
			WriteTextIntoTextWidgets(STATUS_BREAK, "");
		}
		return;
	}

	if(btn == Buttons[BUTTON_UPDATE])
	{
		DisplayScreen();
		return;
	}

#ifdef WORK_IN_MEMORY
	if(btn == Buttons[BUTTON_DUMP])
	{
		WriteTextIntoTextWidgets(STATUS_MESSAGES, "Dumping files...");
		XFlush(mydisplay);
		DumpFiles();
		WriteTextIntoTextWidgets(STATUS_MESSAGES, "");
		return;
	}
#endif

	if(btn == Buttons[BUTTON_QUIT])
	{
		WhichMode = 'q';
		return;
	}

	if(btn == Buttons[BUTTON_WAKEUP])
	{
		Interrupt_Wakeup |= 1;
		return;
	}
}

extern int oldannstate;

void ClearGraphicScreen()
{
	XSetFunction(mydisplay, mygc, GXclear);
	XFillRectangle(mydisplay, GraphicScreen, mygc,
						0, 0, SCREENWIDTH, SCREENHEIGTH);
}

int ProcessXEventsIfNecessary()
{
	XEvent myevent;
	KeySym mykey;
	int i;
	char text[100];
	int chargot;
	char args[100];

	chargot = 0;

	while(chargot==0 && XCheckIfEvent(mydisplay, &myevent, ChooseAll, args))
	{
		switch(myevent.type)
		{
			case Expose:
				if(myevent.xexpose.count==0 && myevent.xexpose.window == hp48)
				{
					oldannstate = -1; DisplayAnnunciators();
					DisplayScreen();
					RedrawKeys();
				}
				else
				if(myevent.xexpose.count==0 &&
								myevent.xexpose.window == Control)
				{
					RefreshButtons();
					WriteDesassText();
					RefreshTextText();
				}
				break;

			case UnmapNotify:
				if(myevent.xunmap.window == Control)
				{
					ControlIconified = 1;
				}
				break;

			case MapNotify:
				if(myevent.xmap.window == Control)
				{
					ControlIconified = 0;
				}
				break;

			case MappingNotify:
				XRefreshKeyboardMapping(&myevent.xmapping);
				break;

			case ButtonPress:
				TreatKey(myevent.xbutton.window);
				if(ControlIconified == 0) TreatBox(myevent.xbutton.window);
				if(ControlIconified == 0) TreatButton(myevent.xbutton.window);
				break;

			case KeyPress:
				i = XLookupString(&myevent.xkey, text, 10, &mykey, 0);
				if(i==1)
				{
					chargot = text[0];
				}
				break;
		}
	}
	return chargot;
}

void CloseWindows()
{
	XFreeGC(mydisplay, mygc);
	if(myxftfont != NULL)
	{
		int s = DefaultScreen(mydisplay);

		XftDrawDestroy(myxftdraw);
		XftColorFree(mydisplay, DefaultVisual(mydisplay, s),
					 DefaultColormap(mydisplay, s), &myxftcolor);
		XftFontClose(mydisplay, myxftfont);
	}
	if(myfontstruct != NULL) XFreeFont(mydisplay, myfontstruct);
	XDestroyWindow(mydisplay, hp48);
	XCloseDisplay(mydisplay);
}
				

void PlcDrawPoint(x, y, p)
int x, y, p;
{
	if(p)
	{
		XSetFunction(mydisplay, mygc, GXset);
	}
	else
	{
		XSetFunction(mydisplay, mygc, GXclear);
	}
	/* one calculator pixel = a square of CalcZoom x CalcZoom screen pixels */
	XFillRectangle(mydisplay, GraphicScreen, mygc,
					HZOOM(x), HZOOM(y), CalcZoom, CalcZoom);
}
void PlcClearAnnunciators()
{
	XClearWindow(mydisplay, AnnunciatorsScreen);
}

unsigned char leftshift[8][8] =
{
	{0, 0, 0, 1, 0, 0, 0, 0},
	{0, 0, 1, 0, 0, 0, 0, 0},
	{0, 1, 1, 1, 1, 1, 1, 0},
	{0, 0, 1, 0, 0, 0, 1, 0},
	{0, 0, 0, 1, 0, 0, 1, 0},
	{0, 0, 0, 0, 0, 0, 1, 0},
	{0, 0, 0, 0, 0, 0, 1, 0},
	{0, 0, 0, 0, 0, 0, 1, 0}
};

unsigned char rightshift[8][8] =
{
	{0, 0, 0, 0, 1, 0, 0, 0}, 
	{0, 0, 0, 0, 0, 1, 0, 0}, 
	{0, 1, 1, 1, 1, 1, 1, 0}, 
	{0, 1, 0, 0, 0, 1, 0, 0}, 
	{0, 1, 0, 0, 1, 0, 0, 0}, 
	{0, 1, 0, 0, 0, 0, 0, 0}, 
	{0, 1, 0, 0, 0, 0, 0, 0}, 
	{0, 1, 0, 0, 0, 0, 0, 0} 
};

unsigned char alpha[8][8] =
{
	{0, 0, 0, 0, 0, 0, 0, 0}, 
	{0, 0, 0, 0, 0, 0, 0, 0}, 
	{0, 0, 1, 1, 0, 1, 0, 0}, 
	{0, 1, 0, 0, 1, 0, 0, 0}, 
	{0, 1, 0, 0, 1, 0, 0, 0}, 
	{0, 1, 0, 0, 1, 0, 0, 0}, 
	{0, 0, 1, 1, 0, 1, 0, 0}, 
	{0, 0, 0, 0, 0, 0, 0, 0} 
};

unsigned char warning[8][8] =
{
	{0, 1, 0, 0, 0, 1, 0, 0}, 
	{0, 1, 0, 0, 0, 1, 0, 0}, 
	{1, 0, 0, 0, 0, 0, 1, 0}, 
	{1, 0, 1, 0, 1, 0, 1, 0}, 
	{1, 0, 1, 0, 1, 0, 1, 0}, 
	{1, 0, 0, 0, 0, 0, 1, 0}, 
	{0, 1, 0, 0, 0, 1, 0, 0}, 
	{0, 1, 0, 0, 0, 1, 0, 0} 
};

unsigned char busy[8][8] =
{
	{0, 0, 0, 0, 0, 0, 0, 0}, 
	{1, 1, 1, 1, 1, 1, 1, 0}, 
	{0, 1, 0, 0, 0, 1, 0, 0}, 
	{0, 0, 1, 0, 1, 0, 0, 0}, 
	{0, 0, 0, 1, 0, 0, 0, 0}, 
	{0, 0, 1, 0, 1, 0, 0, 0}, 
	{0, 1, 1, 1, 1, 1, 0, 0}, 
	{1, 1, 1, 1, 1, 1, 1, 0} 
};

unsigned char transmitting[8][8] =
{
	{0, 0, 0, 0, 0, 0, 0, 0}, 
	{0, 0, 0, 0, 0, 0, 0, 0}, 
	{0, 1, 1, 0, 0, 1, 0, 0}, 
	{1, 0, 0, 1, 0, 1, 1, 0}, 
	{0, 1, 0, 1, 1, 1, 1, 1}, 
	{1, 0, 0, 1, 0, 1, 1, 0}, 
	{0, 1, 1, 0, 0, 1, 0, 0}, 
	{0, 0, 0, 0, 0, 0, 0, 0} 
};

/* Each lit pixel of an annunciator is stored as a zoomed square */

XRectangle leftshiftshape[64];
int    leftshiftn;

XRectangle rightshiftshape[64];
int    rightshiftn;

XRectangle alphashape[64];
int    alphan;

XRectangle warningshape[64];
int    warningn;

XRectangle busyshape[64];
int    busyn;

XRectangle transmittingshape[64];
int    transmittingn;

int InitAnnShape(x, btm, rects)
int x;
unsigned char btm[8][8];
XRectangle *rects;
{
	int i, j, k;

	k = 0;

	for(i=0;i< 8; ++i)
		for(j=0;j<8;++j)
		{
			if(btm[i][j]!=0)
			{
				rects[k].x = HZOOM(j+x);
				rects[k].y = HZOOM(i);
				rects[k].width = CalcZoom;
				rects[k].height = CalcZoom;
				++k;
			}
		}

	return k;
}

/* x positions are given in calculator pixels (InitAnnShape zooms them) */
void InitAnnShapes()
{
	leftshiftn = InitAnnShape(5 + 0*(LCDWIDTH/6), leftshift, leftshiftshape);
	rightshiftn = InitAnnShape(5 + 1*(LCDWIDTH/6), rightshift, rightshiftshape);
	alphan = InitAnnShape(5 + 2*(LCDWIDTH/6), alpha, alphashape);
	warningn = InitAnnShape(5 + 3*(LCDWIDTH/6), warning, warningshape);
	busyn = InitAnnShape(5 + 4*(LCDWIDTH/6), busy, busyshape);
	transmittingn = InitAnnShape(5 + 5*(LCDWIDTH/6), transmitting, transmittingshape);
}

void DispIt(state, shape, n)
int state;
XRectangle *shape;
int n;
{
	if(state) XSetFunction(mydisplay, mygc, GXset);
	else			 XSetFunction(mydisplay, mygc, GXclear);
	XFillRectangles(mydisplay, AnnunciatorsScreen, mygc, shape, n);
}

void PlcDisplayAnnunciators(state)
int state;
{
	DispIt(state&0x01, leftshiftshape, leftshiftn);
	DispIt(state&0x02, rightshiftshape, rightshiftn);
	DispIt(state&0x04, alphashape, alphan);
	DispIt(state&0x08, warningshape, warningn);
	DispIt(state&0x10, busyshape, busyn);
	DispIt(state&0x20, transmittingshape, transmittingn);
}
