#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <ctype.h>
#include <sys/select.h>
#include <sys/time.h>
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

/* Antialiased font used when zooming (NULL : core font myfontstruct).
   myxftfont / myfontstruct / myfont are the current font : the control
   window one, temporarily replaced by the calculator one while the key
   labels are drawn (see RedrawKeyText), as the two windows may have
   different zooms. */
XftFont *myxftfont = NULL;
XftDraw *myxftdraw = NULL;
XftColor myxftcolor;

struct fontset
{
	XftFont *xft;		/* antialiased font, or NULL : */
	XFontStruct *fs;	/* core font */
};

static struct fontset ControlFont, CalcFont;

static void UseFont(struct fontset *f);

int ControlIconified = 0;

/* Control window magnification factor (1 = no zoom), set by --zoom,
   --max-zoom, --control-zoom or --control-max-zoom.
   It may be a decimal value : every on-screen size below is expressed in
   unzoomed pixels and scaled through ZOOM(), which rounds to the nearest
   pixel. Derived sizes are built from these rounded values, so the layout
   stays consistent. */
double Zoom = 1.0;

#define ZOOM(v)			((int)((v)*Zoom + 0.5))

/* The calculator window uses an integer zoom : CalcZoomWanted (set by
   --zoom, --max-zoom, --calc-zoom or --calc-max-zoom) rounded to the
   nearest integer, or less if the window would not fit on the screen (see
   SetCalcZoom). Every pixel of the LCD is then drawn as a square of
   CalcZoom x CalcZoom screen pixels (1 at x1, 4 at x2, 9 at x3). The
   control window (disassembly, buttons, registers) uses the decimal Zoom. */
int CalcZoom = 1;
static double CalcZoomWanted = 1.0;

/* Command line zoom options (see interface.h) */
struct zoomspec ZoomAll, ZoomCalc, ZoomControl;

#define HZOOM(v)		((v)*CalcZoom)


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
		UseFont(&CalcFont);
		PlcDrawCenteredString(mydisplay, keys[i][j], mygc, keywidth[i][j],
								keyheigth[i][j], KeyTexts[i][j]);
		UseFont(&ControlFont);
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
#define COMMANDVMRG		ZOOM(6)
#ifdef WORK_IN_MEMORY
#define COMMANDN		8
#else
#define COMMANDN		7
#endif
/* buttons in COMMANDROWS rows of COMMANDCOLS (see ButtonPos) */
#define COMMANDROWS		2
#define COMMANDCOLS		4
#define COMMANDBTN		((DESASSWIDTH-(COMMANDCOLS-1)*COMMANDHMRG)/COMMANDCOLS)
#define COMMANDSHEIGTH	(COMMANDROWS*COMMANDHEIGTH + (COMMANDROWS-1)*COMMANDVMRG)


#define TEXTSTART		(COMMANDSSTART+COMMANDSHEIGTH+DESASSVMARGIN)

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

/* Options line (check boxes) under the texts */
#define OPTIONSVMRG		ZOOM(10)
#define OPTIONSSTART	(TEXTSTART + ALLTEXTHEIGTH + OPTIONSVMRG)
#define OPTIONSHEIGTH	(OPTIONSVMRG + TEXTHEIGTH)
#define CHECKSIZE		ZOOM(8)
#define CHECKMRG		ZOOM(2)		/* gap between the frame and the tick */
#define CHECKLABELWIDTH	ZOOM(145)	/* 22 characters of 6 points + margin */
#define CHECKHMRG		ZOOM(20)	/* gap between two check boxes */
#define CHECKSTEP		(CHECKSIZE + 2*CBORDER + BOXHMRG + CHECKLABELWIDTH \
						 + CHECKHMRG)

#define CONTROLHEIGTH	(TEXTSTART + ALLTEXTHEIGTH + OPTIONSHEIGTH + BOTTOMMRG)


Window Control;
	Window Desass;
		Window DesassLines[DESASSNLINE];
	Window Buttons[COMMANDN];
	Window AllTexts;
		Window Boxes[TEXTNLINES];
		Window TextLines[TEXTNLINES];
#ifdef AUTORELEASE_KEYS
int Autorelease = 1;
#endif
int StopOnStackOverflow = 0;

/* Check boxes of the options line, from left to right */
struct checkbox
{
	int *value;
	char *label;
	char *on, *off;		/* messages when ticked / unticked */
	Window box, text;	/* the label is clickable too */
};

struct checkbox CheckBoxes[] =
{
#ifdef AUTORELEASE_KEYS
	{ &Autorelease, "Autorelease keys",
		"\n--> Autorelease on\n", "\n--> Autorelease off\n", 0, 0 },
#endif
	{ &StopOnStackOverflow, "Stop on stack overflow",
		"\n--> Stop on stack overflow on\n",
		"\n--> Stop on stack overflow off\n", 0, 0 },
};

#define NCHECKBOXES	((int)(sizeof(CheckBoxes)/sizeof(CheckBoxes[0])))

/* Watermark of the RSTK : horizontal line above the deepest level used
   since the last reset, with the "Reset watermark" button at its end */
#define WMLINEX			(BOXWIDTH+BOXHMRG)	/* as the texts with a box */
#define WMLINEWIDTH		ZOOM(110)	/* "*RSTK[7]=00000" + margin */
#define WMLINEHEIGTH	ZOOM(1)
#define WMBTNWIDTH		ZOOM(100)	/* 15 characters of 6 points + margin */
#define WMBTNHEIGTH		TEXTHEIGTH
#define WMEXHGAP		ZOOM(8)		/* between the button and "Exhausted" */
#define WMEXHWIDTH		ZOOM(225)	/* 35 characters of 6 points + margin */

	Window WatermarkLine = 0;
	Window WatermarkButton = 0;
	Window WatermarkExhausted = 0;	/* "Exhausted" : shown after an overflow */
static int Watermark = 0;			/* levels used : 0 to 8 */
static int Exhausted = 0;			/* 1 : the RSTK overflowed since the reset */
static unsigned long int LastLost = 0;	/* last value lost by an overflow */
static int WatermarkChanged = 0;	/* move delayed while drawing is deferred */

char desasslinestext[DESASSNLINE][1000];
unsigned char DrawBoxes[TEXTNLINES];
char textlinestext[TEXTNLINES][1000];

char ButtonTxt[10][100];
char *OriginalButtonText[COMMANDN] =
{
	"Step", "Run", "Break", "Update DSP", "Quit", "Wakeup", "Reset CPU",
#ifdef WORK_IN_MEMORY
	"Dump Data"
#endif
};

/* Place of each button (row, column) :
	Run    | Step/Stop  | Break     | Reset CPU
	Wakeup | Update DSP | Dump Data | Quit       */
struct { int row, col; } ButtonPos[COMMANDN] =
{
	{ 0, 1 },	/* BUTTON_STEP   */
	{ 0, 0 },	/* BUTTON_RUN    */
	{ 0, 2 },	/* BUTTON_BREAK  */
	{ 1, 1 },	/* BUTTON_UPDATE */
	{ 1, 3 },	/* BUTTON_QUIT   */
	{ 1, 0 },	/* BUTTON_WAKEUP */
	{ 0, 3 },	/* BUTTON_RESET  */
#ifdef WORK_IN_MEMORY
	{ 1, 2 },	/* BUTTON_DUMP   */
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
static void MoveWatermark();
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
	if(WatermarkChanged) MoveWatermark();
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

void PushTextIntoLineTextBuffer();

/* Check box : empty frame, filled square inside when ticked */
void RefreshCheckBox(int i)
{
	struct checkbox *c = &CheckBoxes[i];

	if(c->box == 0) return;

	XClearWindow(mydisplay, c->box);
	if(*c->value)
	{
		XSetFunction(mydisplay, mygc, GXset);
		XFillRectangle(mydisplay, c->box, mygc, CHECKMRG, CHECKMRG,
						CHECKSIZE-2*CHECKMRG, CHECKSIZE-2*CHECKMRG);
	}

	XClearWindow(mydisplay, c->text);
	PlcDrawString(c->text, 0, TextBaseline(TEXTHEIGTH), c->label);
}

void RefreshCheckBoxes()
{
	int i;

	for(i=0; i<NCHECKBOXES; ++i) RefreshCheckBox(i);
}

/* 1 if w is the frame or the label of the check box i */
static int IsCheckBox(int i, Window w)
{
	return CheckBoxes[i].box != 0 &&
		   (w == CheckBoxes[i].box || w == CheckBoxes[i].text);
}

static int TreatCheckBoxes(Window w)
{
	int i;

	for(i=0; i<NCHECKBOXES; ++i)
	{
		if(!IsCheckBox(i, w)) continue;

		*CheckBoxes[i].value = !*CheckBoxes[i].value;
		RefreshCheckBox(i);
		PushTextIntoLineTextBuffer(*CheckBoxes[i].value ? CheckBoxes[i].on
														: CheckBoxes[i].off);
		return 1;
	}
	return 0;
}

void RefreshWatermarkButton()
{
	if(WatermarkButton == 0) return;

	XClearWindow(mydisplay, WatermarkButton);
	XSetFunction(mydisplay, mygc, GXset);
	PlcDrawCenteredString(mydisplay, WatermarkButton, mygc, WMBTNWIDTH,
				WMBTNHEIGTH, "Reset watermark");
}

void RefreshWatermarkExhausted()
{
	char buffer[64];

	if(WatermarkExhausted == 0 || !Exhausted) return;

	snprintf(buffer, sizeof(buffer), "Exhausted   Last lost value : %05lX",
				LastLost);
	XClearWindow(mydisplay, WatermarkExhausted);
	PlcDrawString(WatermarkExhausted, 0, TextBaseline(WMBTNHEIGTH), buffer);
}

/* Put the line between the rows of RSTK[Watermark] and RSTK[Watermark-1]
   (RSTK[7] is at the top) ; under RSTK[0] when nothing has been pushed.
   "Exhausted" follows the button, shown only after an overflow. */
static void MoveWatermark()
{
	int y;

	WatermarkChanged = 0;
	if(WatermarkLine == 0) return;

	y = (REGISTERS_RSTK7 + 8 - Watermark) * TEXTHEIGTH;

	XMoveWindow(mydisplay, WatermarkLine, WMLINEX, y - WMLINEHEIGTH/2);
	XMoveWindow(mydisplay, WatermarkButton, WMLINEX + WMLINEWIDTH,
				y - WMBTNHEIGTH/2 - CBORDER);
	XMoveWindow(mydisplay, WatermarkExhausted,
				WMLINEX + WMLINEWIDTH + WMBTNWIDTH + 2*CBORDER + WMEXHGAP,
				y - WMBTNHEIGTH/2);

	if(Exhausted)
	{
		XMapWindow(mydisplay, WatermarkExhausted);	/* drawn on Expose */
		RefreshWatermarkExhausted();
	}
	else
	{
		XUnmapWindow(mydisplay, WatermarkExhausted);
	}
}

/* Called by the emulator : 1 after an overflow of the RSTK (lost : the
   value that fell off the stack), 0 on reset */
void SetStackExhausted(int e, unsigned long int lost)
{
	e = (e != 0);
	if(e == Exhausted && (!e || lost == LastLost)) return;

	Exhausted = e;
	if(e) LastLost = lost;
	if(DeferDrawing) WatermarkChanged = 1;
	else MoveWatermark();
}

/* Called by the emulator when the watermark changes */
void SetStackWatermark(int levels)
{
	if(levels < 0) levels = 0;
	if(levels > 8) levels = 8;
	if(levels == Watermark) return;

	Watermark = levels;
	if(DeferDrawing) WatermarkChanged = 1;
	else MoveWatermark();
}

static int TreatWatermark(Window w)
{
	if(WatermarkButton == 0 || w != WatermarkButton) return 0;

	ResetStackWatermark();		/* em.c : calls SetStackWatermark() */
	PushTextIntoLineTextBuffer("\n--> Watermark reset\n");
	return 1;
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
				DESASSHMRG + ButtonPos[i].col*(COMMANDBTN+COMMANDHMRG),
				COMMANDSSTART + ButtonPos[i].row*(COMMANDHEIGTH+COMMANDVMRG),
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

	/* RSTK watermark : created after the text lines so that it is above
	   them ; the line is a thin black window */
	WatermarkLine = XCreateSimpleWindow(mydisplay, AllTexts,
			0, 0, WMLINEWIDTH, WMLINEHEIGTH, 0, black, black);
	XMapWindow(mydisplay, WatermarkLine);

	WatermarkButton = XCreateSimpleWindow(mydisplay, AllTexts,
			0, 0, WMBTNWIDTH, WMBTNHEIGTH, CBORDER, black, white);
	XSelectInput(mydisplay, WatermarkButton, ButtonPressMask | ExposureMask);
	XMapWindow(mydisplay, WatermarkButton);

	WatermarkExhausted = XCreateSimpleWindow(mydisplay, AllTexts,
			0, 0, WMEXHWIDTH, WMBTNHEIGTH, 0, black, white);
	XSelectInput(mydisplay, WatermarkExhausted, ExposureMask);
	/* mapped by MoveWatermark() after an overflow */

	MoveWatermark();

	/* check boxes ; the label is clickable too */
	for(i=0; i<NCHECKBOXES; ++i)
	{
		CheckBoxes[i].box = XCreateSimpleWindow(mydisplay, Control,
				DESASSHMRG + i*CHECKSTEP,
				OPTIONSSTART + (TEXTHEIGTH-CHECKSIZE)/2,
				CHECKSIZE, CHECKSIZE, CBORDER, black, white);
		XSelectInput(mydisplay, CheckBoxes[i].box,
						ButtonPressMask | ExposureMask);
		XMapWindow(mydisplay, CheckBoxes[i].box);

		CheckBoxes[i].text = XCreateSimpleWindow(mydisplay, Control,
				DESASSHMRG + i*CHECKSTEP + CHECKSIZE + 2*CBORDER + BOXHMRG,
				OPTIONSSTART, CHECKLABELWIDTH, TEXTHEIGTH, 0, black, white);
		XSelectInput(mydisplay, CheckBoxes[i].text,
						ButtonPressMask | ExposureMask);
		XMapWindow(mydisplay, CheckBoxes[i].text);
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

/* Integer zoom of the calculator window : CalcZoomWanted rounded to the
   nearest integer, decreased (down to 1) while the window does not fit on
   the screen. */
static void SetCalcZoom(int sw, int sh)
{
	CalcZoom = (int)(CalcZoomWanted + 0.5);
	if(CalcZoom < 1) CalcZoom = 1;

	while(CalcZoom > 1 && !CalcFits(CalcZoom, sw, sh)) --CalcZoom;

	if((double)CalcZoom != CalcZoomWanted)
	{
		fprintf(stderr, "Calculator window : zoom x%d\n", CalcZoom);
	}
}

/* Does the control window, at the zoom z, fit on a sw x sh screen ? */
static int ControlFits(double z, int sw, int sh)
{
	double saved = Zoom;
	int fits;

	Zoom = z;
	fits = CONTROLWIDTH + 2*CBORDER <= (int)(sw * SCREEN_USABLE_WIDTH) &&
		   CONTROLHEIGTH + 2*CBORDER <= (int)(sh * SCREEN_USABLE_HEIGTH);
	Zoom = saved;

	return fits;
}

/* Biggest zoom in [ZOOM_MIN, ZOOM_MAX], by steps of 0.01, at which the
   window tested by fits() fits on a sw x sh screen. Returns 0 if it
   doesn't fit even at ZOOM_MIN. (The calculator window is tested at a
   decimal zoom : SetCalcZoom then chooses an integer zoom that fits.) */
static double BestZoom(int (*fits)(double, int, int), int sw, int sh)
{
	int k;

	for(k = (int)(ZOOM_MAX*100 + 0.5); k >= (int)(ZOOM_MIN*100 + 0.5); --k)
	{
		if(fits(k / 100.0, sw, sh)) return k / 100.0;
	}
	return 0.0;
}

/* Screen size of a --xxx-max-zoom option */
static void SpecScreen(struct zoomspec *z, int *sw, int *sh)
{
	if(z->screenauto)
	{
		*sw = DisplayWidth(mydisplay, DefaultScreen(mydisplay));
		*sh = DisplayHeight(mydisplay, DefaultScreen(mydisplay));
	}
	else
	{
		*sw = z->width;
		*sh = z->height;
	}
}

/* Zoom of a window ("which" : name used in the messages) according to its
   option z : best (biggest zoom that fits on the screen) is used for
   ZOOMSPEC_MAX. */
static double SpecZoom(struct zoomspec *z, double best, char *which)
{
	int sw, sh;

	switch(z->kind)
	{
	case ZOOMSPEC_VALUE:
		return z->value;

	case ZOOMSPEC_MAX:
		SpecScreen(z, &sw, &sh);
		if(best <= 0)
		{
			fprintf(stderr, "Warning : the %s doesn't fit on a %dx%d screen"
					" even without zoom\n", which, sw, sh);
			return ZOOM_MIN;
		}
		fprintf(stderr, "Screen %s (%dx%d) : %s zoom x%g\n",
				z->name, sw, sh, which, best);
		return best;
	}
	return 1.0;
}

/* Set Zoom and CalcZoom from the command line options : for each window,
   its specific option if given, the general one otherwise. */
static void ResolveZooms()
{
	struct zoomspec *calc = ZoomCalc.kind != ZOOMSPEC_NONE ? &ZoomCalc : &ZoomAll;
	struct zoomspec *ctl = ZoomControl.kind != ZOOMSPEC_NONE ? &ZoomControl : &ZoomAll;
	double calcbest = 0.0, ctlbest = 0.0;
	int sw, sh;

	if(calc->kind == ZOOMSPEC_MAX)
	{
		SpecScreen(calc, &sw, &sh);
		calcbest = BestZoom(CalcFits, sw, sh);
	}
	if(ctl->kind == ZOOMSPEC_MAX)
	{
		SpecScreen(ctl, &sw, &sh);
		ctlbest = BestZoom(ControlFits, sw, sh);
	}

	if(calc == &ZoomAll && ctl == &ZoomAll && ZoomAll.kind == ZOOMSPEC_MAX)
	{
		/* --max-zoom alone : the same zoom for both windows, the biggest at
		   which both of them fit */
		double best = calcbest < ctlbest ? calcbest : ctlbest;

		Zoom = CalcZoomWanted = SpecZoom(&ZoomAll, best, "windows");
	}
	else
	{
		CalcZoomWanted = SpecZoom(calc, calcbest, "calculator window");
		Zoom = SpecZoom(ctl, ctlbest, "control window");
	}

	SetCalcZoom(DisplayWidth(mydisplay, DefaultScreen(mydisplay)),
				DisplayHeight(mydisplay, DefaultScreen(mydisplay)));
}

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

/* Load a fixed-width font whose size matches the zoom factor z of a window
   (target size : its zoomed character cell height, never exceeded). The categories above are
   tried in order; in each one the biggest font wins. Falls back to the
   biggest bitmap font found, then to BASEFONT. */
static XFontStruct *LoadZoomedFont(int target, double z)
{
	static const char *patterns[] =
	{
		"-*-*-medium-r-normal--*-*-*-*-c-*-iso8859-1",
		"-*-*-medium-r-normal--*-*-*-*-m-*-iso8859-1",
		NULL
	};
	char **list;
	int count, i, p, n, px, tier, rank, t;
	char buf[300], candidate[300];
	char best[NTIERS][300];
	int bestpx[NTIERS], bestrank[NTIERS];
	char *f[XLFDFIELDS];
	char *chosen = NULL;
	XFontStruct *fs;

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
			fprintf(stderr, "Zoom x%g : using font %s\n", z, chosen);
			return fs;
		}
	}

	fprintf(stderr, "Zoom x%g : no bigger fixed font found, using %s\n",
			z, BASEFONT);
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

/* Open an antialiased font for the zoom z of a window : the biggest pixel
   size whose line height and character width fit in its zoomed BASEFONT
   cell (cellh x cellw).
   Returns NULL without zoom (BASEFONT is sharper at that size) or if none
   of XftFamilies is installed. */
static XftFont *LoadXftFont(int screen, int cellh, int cellw, double z)
{
	int f, px;
	char name[100];
	XftFont *font;
	FcChar8 *family;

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
						z, name);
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

/* Load the font of a window whose character cell is cellh x cellw (zoom z,
   for the messages) : antialiased if possible, core font otherwise */
static void LoadFontSet(struct fontset *f, int screen, int cellh, int cellw,
						double z)
{
	f->xft = LoadXftFont(screen, cellh, cellw, z);
	f->fs = NULL;
	if(f->xft == NULL)
	{
		f->fs = LoadZoomedFont(cellh, z);
		if(f->fs == NULL)
		{
			fprintf(stderr, "unable to load font %s...\n", BASEFONT);
			exit(1);
		}
	}
}

/* Make f the current font (used by PlcDrawString & co) */
static void UseFont(struct fontset *f)
{
	myxftfont = f->xft;
	myfontstruct = f->fs;
	if(f->fs != NULL)
	{
		myfont = f->fs->fid;
		XSetFont(mydisplay, mygc, myfont);
	}
}

static void FreeFontSet(struct fontset *f)
{
	if(f->xft != NULL) XftFontClose(mydisplay, f->xft);
	if(f->fs != NULL) XFreeFont(mydisplay, f->fs);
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

	ResolveZooms();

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

	/* one font per window, each one sized for its zoom */
	LoadFontSet(&ControlFont, myscreen, ZOOM(BASEFONTPIXELS),
				ZOOM(BASEFONTWIDTH), Zoom);
	if(HZOOM(BASEFONTPIXELS) == ZOOM(BASEFONTPIXELS) &&
	   HZOOM(BASEFONTWIDTH) == ZOOM(BASEFONTWIDTH))
	{
		CalcFont = ControlFont;	/* same character cell : shared */
	}
	else
	{
		LoadFontSet(&CalcFont, myscreen, HZOOM(BASEFONTPIXELS),
					HZOOM(BASEFONTWIDTH), CalcZoom);
	}

	if(ControlFont.xft != NULL || CalcFont.xft != NULL)
	{
		myxftdraw = XftDrawCreate(mydisplay, hp48,
				DefaultVisual(mydisplay, myscreen),
				DefaultColormap(mydisplay, myscreen));
		AllocXftColor(myscreen, black);
	}
	UseFont(&ControlFont);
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
	int i;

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

	/* the other registers : edited by em.c */
	if(box != 0) for(i=0; i<TEXTNLINES; ++i)
	{
		if(DrawBoxes[i] && box == Boxes[i])
		{
			EditRegister(i);
			return;
		}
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

	if(btn == Buttons[BUTTON_RESET])
	{
		ResetCPU();
		return;
	}
}

extern int oldannstate;

/* What is drawn on the LCD window : only the pixels that change are sent
   to the X server. The display controller refreshes one line every
   DISPLAY_TICK, i.e. the whole screen many times per second, and drawing
   every pixel again (or clearing the screen while it is off) flooded the
   server : the control window then did not respond, mainly in SHUTDOWN. */
#define LCDW	131
#define LCDH	64
static signed char LcdPixel[LCDH][LCDW];	/* -1 : unknown */
static int LcdCleared = 0;					/* 1 : known to be all clear */
static int LcdCacheValid = 0;

/* The window content is lost or unknown : draw everything again */
void InvalidateLcdCache()
{
	memset(LcdPixel, -1, sizeof(LcdPixel));
	LcdCleared = 0;
	LcdCacheValid = 1;
}

/* Called at every display tick while the display is off : only cleared
   once (see PlcDrawPoint) */
void ClearGraphicScreen()
{
	if(LcdCacheValid && LcdCleared) return;

	XSetFunction(mydisplay, mygc, GXclear);
	XFillRectangle(mydisplay, GraphicScreen, mygc,
						0, 0, SCREENWIDTH, SCREENHEIGTH);

	memset(LcdPixel, 0, sizeof(LcdPixel));
	LcdCleared = 1;
	LcdCacheValid = 1;
}

/* Events that only keep the windows up to date (redraw, iconification) :
   handled the same way in the main loop and in the input dialog */
static void HandleWindowEvent(XEvent *ev)
{
	switch(ev->type)
	{
		case Expose:
			if(ev->xexpose.count!=0) break;

			if(ev->xexpose.window == hp48)
			{
				oldannstate = -1; DisplayAnnunciators();
				DisplayScreen();
				RedrawKeys();
			}
			else
			if(ev->xexpose.window == Control)
			{
				RefreshButtons();
				WriteDesassText();
				RefreshTextText();
				RefreshCheckBoxes();
				RefreshWatermarkButton();
				RefreshWatermarkExhausted();
			}
			else
			if(ev->xexpose.window == WatermarkButton)
			{
				RefreshWatermarkButton();
			}
			else
			if(ev->xexpose.window == WatermarkExhausted)
			{
				RefreshWatermarkExhausted();
			}
			else
			{
				int i;

				for(i=0; i<NCHECKBOXES; ++i)
				{
					if(IsCheckBox(i, ev->xexpose.window)) RefreshCheckBox(i);
				}
			}
			break;

		case UnmapNotify:
			if(ev->xunmap.window == Control)
			{
				ControlIconified = 1;
			}
			break;

		case MapNotify:
			if(ev->xmap.window == Control)
			{
				ControlIconified = 0;
			}
			break;

		case MappingNotify:
			XRefreshKeyboardMapping(&ev->xmapping);
			break;
	}
}

/* ------------------------------------------------------------------------
   Hexadecimal input dialog (Jump to address, Set breakpoint...) : a small
   window over the disassembly area, with an edit field, an OK and a
   CANCEL button. The field accepts only hexadecimal digits ; the cursor
   blinks and may be moved with the arrows, Home, End or the mouse.
   At first, the default value is selected : typing a digit replaces it.
   ------------------------------------------------------------------------ */

#define DLGMRG			ZOOM(10)
#define DLGWIDTH		ZOOM(260)
#define DLGLABELY		DLGMRG
#define DLGFIELDY		(DLGLABELY + TEXTHEIGTH + ZOOM(6))
#define DLGFIELDHEIGTH	ZOOM(14)
#define DLGFIELDWIDTH	(DLGWIDTH - 2*DLGMRG - 2*CBORDER)
#define DLGTEXTX		ZOOM(3)
#define DLGBTNY			(DLGFIELDY + DLGFIELDHEIGTH + 2*CBORDER + ZOOM(10))
#define DLGBTNWIDTH		ZOOM(80)
#define DLGHEIGTH		(DLGBTNY + COMMANDHEIGTH + 2*CBORDER + DLGMRG)
#define DLGBLINKMS		500
#define DLGMAXLEN		100

static Window Dialog = 0, DialogLabel, DialogField, DialogOK, DialogCancel;

static void CreateDialog()
{
	int x = DESASSHMRG + (DESASSWIDTH - DLGWIDTH) / 2;
	int y = DESASSVMARGIN + (DESASSHEIGTH - DLGHEIGTH) / 2;

	if(Dialog != 0) return;

	Dialog = XCreateSimpleWindow(mydisplay, Control, x, y,
					DLGWIDTH, DLGHEIGTH, CBORDER, black, white);
	DialogLabel = XCreateSimpleWindow(mydisplay, Dialog, DLGMRG, DLGLABELY,
					DLGWIDTH - 2*DLGMRG, TEXTHEIGTH, 0, black, white);
	DialogField = XCreateSimpleWindow(mydisplay, Dialog, DLGMRG, DLGFIELDY,
					DLGFIELDWIDTH, DLGFIELDHEIGTH, CBORDER, black, white);
	DialogOK = XCreateSimpleWindow(mydisplay, Dialog,
					DLGWIDTH/2 - ZOOM(10) - DLGBTNWIDTH - 2*CBORDER, DLGBTNY,
					DLGBTNWIDTH, COMMANDHEIGTH, CBORDER, black, white);
	DialogCancel = XCreateSimpleWindow(mydisplay, Dialog,
					DLGWIDTH/2 + ZOOM(10), DLGBTNY,
					DLGBTNWIDTH, COMMANDHEIGTH, CBORDER, black, white);

	XSelectInput(mydisplay, Dialog, KeyPressMask | ExposureMask);
	XSelectInput(mydisplay, DialogLabel, KeyPressMask | ExposureMask);
	XSelectInput(mydisplay, DialogField,
					KeyPressMask | ExposureMask | ButtonPressMask);
	XSelectInput(mydisplay, DialogOK,
					KeyPressMask | ExposureMask | ButtonPressMask);
	XSelectInput(mydisplay, DialogCancel,
					KeyPressMask | ExposureMask | ButtonPressMask);

	XMapSubwindows(mydisplay, Dialog);	/* shown with Dialog only */
}

/* Buttons of the choice dialog (ChooseValue) : created on demand, mapped
   only while used (the field, OK and CANCEL are then unmapped) */
#define DLGMAXCHOICES	4
#define DLGCHOICEGAP	ZOOM(10)

static Window DialogChoices[DLGMAXCHOICES];
static int DialogChoiceWidth;

static void CreateChoiceButtons(int n)
{
	int i, x;

	if(n > DLGMAXCHOICES) n = DLGMAXCHOICES;

	DialogChoiceWidth = (DLGWIDTH - 2*DLGMRG - (n-1)*DLGCHOICEGAP) / n
						- 2*CBORDER;

	for(i=0, x=DLGMRG; i<n; ++i, x += DialogChoiceWidth + 2*CBORDER + DLGCHOICEGAP)
	{
		if(DialogChoices[i] == 0)
		{
			DialogChoices[i] = XCreateSimpleWindow(mydisplay, Dialog,
						x, DLGBTNY, DialogChoiceWidth, COMMANDHEIGTH,
						CBORDER, black, white);
			XSelectInput(mydisplay, DialogChoices[i],
						KeyPressMask | ExposureMask | ButtonPressMask);
		}
		else
		{
			XMoveResizeWindow(mydisplay, DialogChoices[i],
						x, DLGBTNY, DialogChoiceWidth, COMMANDHEIGTH);
		}
	}
}

/* Width in pixels of the n first characters of s */
static int PlcTextWidth(const char *s, int n)
{
	if(myxftfont != NULL)
	{
		XGlyphInfo g;
		XftTextExtents8(mydisplay, myxftfont, (const FcChar8 *)s, n, &g);
		return g.xOff;
	}
	return XTextWidth(myfontstruct, s, n);
}

static void DrawDialogField(char *buf, int pos, int sel, int cursoron)
{
	int len = strlen(buf);
	int cw = ZOOM(1) < 1 ? 1 : ZOOM(1);

	XClearWindow(mydisplay, DialogField);
	PlcDrawString(DialogField, DLGTEXTX, TextBaseline(DLGFIELDHEIGTH), buf);

	if(sel && len > 0)	/* selected text is shown in reverse video */
	{
		XSetFunction(mydisplay, mygc, GXxor);
		XFillRectangle(mydisplay, DialogField, mygc,
					DLGTEXTX - ZOOM(1), ZOOM(2),
					PlcTextWidth(buf, len) + 2*ZOOM(1),
					DLGFIELDHEIGTH - 2*ZOOM(2));
	}

	if(cursoron)
	{
		XSetFunction(mydisplay, mygc, sel ? GXxor : GXset);
		XFillRectangle(mydisplay, DialogField, mygc,
					DLGTEXTX + PlcTextWidth(buf, pos) - cw/2, ZOOM(2),
					cw, DLGFIELDHEIGTH - 2*ZOOM(2));
	}
	XFlush(mydisplay);
}

static void DrawDialog(char *question, char *buf, int pos, int sel, int cursoron)
{
	XClearWindow(mydisplay, DialogLabel);
	PlcDrawString(DialogLabel, 0, TextBaseline(TEXTHEIGTH), question);

	XClearWindow(mydisplay, DialogOK);
	XSetFunction(mydisplay, mygc, GXset);
	PlcDrawCenteredString(mydisplay, DialogOK, mygc, DLGBTNWIDTH,
					COMMANDHEIGTH, "OK");

	XClearWindow(mydisplay, DialogCancel);
	XSetFunction(mydisplay, mygc, GXset);
	PlcDrawCenteredString(mydisplay, DialogCancel, mygc, DLGBTNWIDTH,
					COMMANDHEIGTH, "CANCEL");

	DrawDialogField(buf, pos, sel, cursoron);
}

/* Wait for an X event at most ms milliseconds : 1 if one is pending */
int WaitXEvent(int ms)
{
	fd_set fds;
	struct timeval tv;
	int fd = ConnectionNumber(mydisplay);

	XFlush(mydisplay);
	if(XPending(mydisplay)) return 1;

	FD_ZERO(&fds);
	FD_SET(fd, &fds);
	tv.tv_sec = ms / 1000;
	tv.tv_usec = (ms % 1000) * 1000;

	return select(fd+1, &fds, NULL, NULL, &tv) > 0 && XPending(mydisplay);
}

/* Is c one of the allowed digits ? (letters in uppercase in digits) */
static int AllowedDigit(int c, const char *digits)
{
	c = toupper((unsigned char)c);
	return c != '\0' && strchr(digits, c) != NULL;
}

/* Ask for an hexadecimal value of at most maxlen digits (uppercase in
   answer). Returns 1 if validated (OK or Return), 0 if cancelled (CANCEL
   or Escape). answer must hold maxlen+1 characters. */
int EditHexValue(char *question, char *answer, char *def, int maxlen)
{
	return EditValue(question, answer, def, maxlen, HEX_DIGITS);
}

/* Same with any set of digits (HEX_DIGITS, DEC_DIGITS, BIN_DIGITS...) */
int EditValue(char *question, char *answer, char *def, int maxlen, char *digits)
{
	char buf[DLGMAXLEN+1];
	int len, pos, i, best, d;
	int sel;			/* default value still selected */
	int cursoron = 1;
	int result = -1;
	XEvent ev;
	KeySym key;
	char text[10];
	int n;

	if(maxlen > DLGMAXLEN) maxlen = DLGMAXLEN;

	/* keep only the allowed digits of the default value */
	for(len=0, i=0; def[i] != '\0' && len < maxlen; ++i)
	{
		if(AllowedDigit(def[i], digits)) buf[len++] = toupper((unsigned char)def[i]);
	}
	buf[len] = '\0';
	pos = len;
	sel = (len > 0);

	CreateDialog();
	XMapRaised(mydisplay, Dialog);
	DrawDialog(question, buf, pos, sel, cursoron);

	while(result < 0)
	{
		if(!WaitXEvent(DLGBLINKMS))
		{
			cursoron = !cursoron;		/* nothing happened : blink */
			DrawDialogField(buf, pos, sel, cursoron);
			continue;
		}

		XNextEvent(mydisplay, &ev);

		switch(ev.type)
		{
			case Expose:
				if(ev.xexpose.window == Dialog || ev.xexpose.window == DialogLabel
				|| ev.xexpose.window == DialogField || ev.xexpose.window == DialogOK
				|| ev.xexpose.window == DialogCancel)
				{
					if(ev.xexpose.count == 0)
						DrawDialog(question, buf, pos, sel, cursoron);
				}
				else HandleWindowEvent(&ev);
				break;

			case ButtonPress:
				if(ev.xbutton.window == DialogOK) result = 1;
				else
				if(ev.xbutton.window == DialogCancel) result = 0;
				else
				if(ev.xbutton.window == DialogField)
				{
					/* cursor on the nearest character boundary */
					best = 0;
					for(i=0; i<=len; ++i)
					{
						d = abs(DLGTEXTX + PlcTextWidth(buf, i) - ev.xbutton.x);
						if(i==0 || d < abs(DLGTEXTX + PlcTextWidth(buf, best) - ev.xbutton.x))
							best = i;
					}
					pos = best;
					sel = 0;
				}
				else XBell(mydisplay, 0);	/* the dialog is modal */
				break;

			case KeyPress:
				n = XLookupString(&ev.xkey, text, sizeof(text)-1, &key, 0);

				switch(key)
				{
					case XK_Return: case XK_KP_Enter:
						result = 1;
						break;

					case XK_Escape:
						result = 0;
						break;

					case XK_Left: case XK_KP_Left:
						if(sel) pos = 0; else if(pos > 0) --pos;
						sel = 0;
						break;

					case XK_Right: case XK_KP_Right:
						if(!sel && pos < len) ++pos;
						sel = 0;
						break;

					case XK_Home: case XK_KP_Home:
						pos = 0; sel = 0;
						break;

					case XK_End: case XK_KP_End:
						pos = len; sel = 0;
						break;

					case XK_BackSpace:
						if(sel) { len = pos = 0; buf[0] = '\0'; sel = 0; break; }
						if(pos == 0) { XBell(mydisplay, 0); break; }
						memmove(buf+pos-1, buf+pos, len-pos+1);
						--pos; --len;
						break;

					case XK_Delete: case XK_KP_Delete:
						if(sel) { len = pos = 0; buf[0] = '\0'; sel = 0; break; }
						if(pos == len) { XBell(mydisplay, 0); break; }
						memmove(buf+pos, buf+pos+1, len-pos);
						--len;
						break;

					default:
						if(n != 1) break;	/* Shift, Ctrl... alone */

						if(!AllowedDigit(text[0], digits))
						{
							XBell(mydisplay, 0);
							break;
						}
						if(sel)		/* replaces the selected default value */
						{
							len = pos = 0; buf[0] = '\0'; sel = 0;
						}
						if(pos < len && len == maxlen)	/* full : overwrite */
						{
							buf[pos++] = toupper((unsigned char)text[0]);
						}
						else
						if(len < maxlen)		/* insert */
						{
							memmove(buf+pos+1, buf+pos, len-pos+1);
							buf[pos++] = toupper((unsigned char)text[0]);
							++len;
						}
						else XBell(mydisplay, 0);
						break;
				}
				break;

			default:
				HandleWindowEvent(&ev);
				break;
		}

		/* after an action, the cursor is shown at once */
		cursoron = 1;
		DrawDialogField(buf, pos, sel, cursoron);
	}

	XUnmapWindow(mydisplay, Dialog);
	WriteDesassText();		/* the disassembly was hidden by the dialog */
	XFlush(mydisplay);

	strcpy(answer, result ? buf : "");
	return result;
}

static void DrawChoices(char *question, char **labels, int n, int focus)
{
	int i;

	XClearWindow(mydisplay, DialogLabel);
	PlcDrawString(DialogLabel, 0, TextBaseline(TEXTHEIGTH), question);

	for(i=0; i<n; ++i)
	{
		XClearWindow(mydisplay, DialogChoices[i]);
		XSetFunction(mydisplay, mygc, GXset);
		PlcDrawCenteredString(mydisplay, DialogChoices[i], mygc,
					DialogChoiceWidth, COMMANDHEIGTH, labels[i]);
		if(i == focus)	/* keyboard choice in reverse video */
		{
			XSetFunction(mydisplay, mygc, GXxor);
			XFillRectangle(mydisplay, DialogChoices[i], mygc,
					0, 0, DialogChoiceWidth, COMMANDHEIGTH);
		}
	}
	XFlush(mydisplay);
}

/* Ask to choose between n buttons (at most DLGMAXCHOICES) ; def is the
   button initially selected for the keyboard (arrows, Tab, Return).
   Returns the index of the chosen button, -1 if Escape. */
int ChooseValue(char *question, char **labels, int n, int def)
{
	int i, focus = def, result = -2;
	XEvent ev;
	KeySym key;
	char text[10];

	if(n > DLGMAXCHOICES) n = DLGMAXCHOICES;
	if(focus < 0 || focus >= n) focus = 0;

	CreateDialog();
	CreateChoiceButtons(n);

	XUnmapWindow(mydisplay, DialogField);
	XUnmapWindow(mydisplay, DialogOK);
	XUnmapWindow(mydisplay, DialogCancel);
	for(i=0; i<n; ++i) XMapWindow(mydisplay, DialogChoices[i]);
	XMapRaised(mydisplay, Dialog);
	DrawChoices(question, labels, n, focus);

	while(result == -2)
	{
		XNextEvent(mydisplay, &ev);

		switch(ev.type)
		{
			case Expose:
				if(ev.xexpose.window == DialogLabel || ev.xexpose.window == Dialog)
				{
					if(ev.xexpose.count == 0) DrawChoices(question, labels, n, focus);
					break;
				}
				for(i=0; i<n; ++i)
				{
					if(ev.xexpose.window == DialogChoices[i]) break;
				}
				if(i<n)
				{
					if(ev.xexpose.count == 0) DrawChoices(question, labels, n, focus);
				}
				else HandleWindowEvent(&ev);
				break;

			case ButtonPress:
				for(i=0; i<n; ++i)
				{
					if(ev.xbutton.window == DialogChoices[i]) result = i;
				}
				if(result == -2) XBell(mydisplay, 0);	/* modal */
				break;

			case KeyPress:
				XLookupString(&ev.xkey, text, sizeof(text)-1, &key, 0);

				switch(key)
				{
					case XK_Return: case XK_KP_Enter: case XK_space:
						result = focus;
						break;

					case XK_Escape:
						result = -1;
						break;

					case XK_Left: case XK_KP_Left: case XK_ISO_Left_Tab:
						focus = (focus + n - 1) % n;
						break;

					case XK_Right: case XK_KP_Right: case XK_Tab:
						focus = (focus + 1) % n;
						break;

					default:
						break;
				}
				DrawChoices(question, labels, n, focus);
				break;

			default:
				HandleWindowEvent(&ev);
				break;
		}
	}

	XUnmapWindow(mydisplay, Dialog);
	for(i=0; i<n; ++i) XUnmapWindow(mydisplay, DialogChoices[i]);
	XMapWindow(mydisplay, DialogField);
	XMapWindow(mydisplay, DialogOK);
	XMapWindow(mydisplay, DialogCancel);
	WriteDesassText();		/* the disassembly was hidden by the dialog */
	XFlush(mydisplay);

	return result;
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
			case UnmapNotify:
			case MapNotify:
			case MappingNotify:
				HandleWindowEvent(&myevent);
				break;

			case ButtonPress:
				TreatKey(myevent.xbutton.window);
				if(ControlIconified == 0) TreatBox(myevent.xbutton.window);
				if(ControlIconified == 0) TreatButton(myevent.xbutton.window);
				if(ControlIconified == 0) TreatCheckBoxes(myevent.xbutton.window);
				if(ControlIconified == 0) TreatWatermark(myevent.xbutton.window);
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
	if(myxftdraw != NULL)
	{
		int s = DefaultScreen(mydisplay);

		XftDrawDestroy(myxftdraw);
		XftColorFree(mydisplay, DefaultVisual(mydisplay, s),
					 DefaultColormap(mydisplay, s), &myxftcolor);
	}
	if(CalcFont.xft != ControlFont.xft || CalcFont.fs != ControlFont.fs)
	{
		FreeFontSet(&CalcFont);
	}
	FreeFontSet(&ControlFont);
	XDestroyWindow(mydisplay, hp48);
	XCloseDisplay(mydisplay);
}
				

/* One LCD pixel, sent only if it changed (see ClearGraphicScreen) */
void PlcDrawPoint(x, y, p)
int x, y, p;
{
	p = (p != 0);

	if(!LcdCacheValid) InvalidateLcdCache();
	if(x >= 0 && x < LCDW && y >= 0 && y < LCDH)
	{
		if(LcdPixel[y][x] == p) return;
		LcdPixel[y][x] = p;
	}
	if(p) LcdCleared = 0;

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
