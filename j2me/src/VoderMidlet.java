import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Display;
import javax.microedition.lcdui.Displayable;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;

/* Voder OS Mini - MIDP 1.0 / CLDC 1.0 compatible build for old Samsung phones.
   All screen classes are top-level: old CLDC class loaders choke on "$" names. */
public class VoderMidlet extends MIDlet {
    static VoderMidlet instance;
    Display display;
    MenuScreen menu;

    public VoderMidlet() {
        instance = this;
    }

    public void startApp() {
        display = Display.getDisplay(this);
        menu = new MenuScreen();
        display.setCurrent(menu);
    }

    public void pauseApp() {}

    public void destroyApp(boolean unconditional) {
        if (menu != null) menu.stop();
    }

    static void show(Displayable d) {
        instance.display.setCurrent(d);
    }

    /* ---------- helper: map phone keys to game actions ---------- */
    /* MIDP gives device keys negative codes: -1 up, -2 down, -3 left,
       -4 right, -5 fire/OK. Numeric keys are 48..57. */
    static int actionOf(int keyCode) {
        switch (keyCode) {
            case -1: case 1: case 38: case 50: return A_UP;
            case -2: case 6: case 40: case 56: return A_DOWN;
            case -3: case 2: case 37: case 52: return A_LEFT;
            case -4: case 5: case 39: case 54: return A_RIGHT;
            case -5: case -6: case -7: case 8: case 13: case 53: return A_FIRE;
            case 49: case 51: return A_ROT;
            case 55: case 57: return 99; /* hard drop */
            default: return 0;
        }
    }

    /* Hide the phone's title/softkey bar when the device supports it
       (MIDP 2.0). On MIDP 1.0 this throws and is simply ignored. */
    static void goFullScreen(Canvas c) {
        try {
            c.setFullScreenMode(true);
        } catch (Throwable t) {
            /* MIDP 1.0: no such method */
        }
    }


    static final int A_UP = 1;
    static final int A_DOWN = 2;
    static final int A_LEFT = 3;
    static final int A_RIGHT = 4;
    static final int A_FIRE = 5;
    static final int A_ROT = 6;

    static int rngSeed = 0x1234567;
    static int lastKey = 0;

    static int rand7() {
        rngSeed ^= rngSeed << 13;
        rngSeed ^= rngSeed >>> 17;
        rngSeed ^= rngSeed << 5;
        return (rngSeed & 0x7FFFFFFF) % 7;
    }

    static int minOf(int a, int b) { return a < b ? a : b; }

    /* CLDC has StringBuffer but NOT StringBuilder. Never rely on javac's
       implicit string concatenation (it emits StringBuilder). */
    static String cat(String a, String b) {
        StringBuffer sb = new StringBuffer();
        sb.append(a);
        sb.append(b);
        return sb.toString();
    }

    static String cat(String a, int n) {
        StringBuffer sb = new StringBuffer();
        sb.append(a);
        sb.append(n);
        return sb.toString();
    }

    static String scoreStr(int s, int l) {
        StringBuffer sb = new StringBuffer();
        sb.append("S:");
        sb.append(s);
        sb.append(" L:");
        sb.append(l);
        return sb.toString();
    }
}
