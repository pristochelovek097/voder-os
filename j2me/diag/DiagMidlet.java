import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.Display;

/* Diagnostic MIDlet: tries each piece of Voder OS in turn and prints the
   result (or the exact exception class) on screen. No nested classes. */
public class DiagMidlet extends MIDlet {
    static String[] log = new String[14];
    static int n = 0;
    static DiagMidlet self;

    public DiagMidlet() {
        self = this;
    }

    static void line(String s) {
        if (n < log.length) log[n++] = s;
    }

    static String str(Object o) {
        if (o == null) return "null";
        StringBuffer sb = new StringBuffer();
        sb.append(o.toString());
        return sb.toString();
    }

    static void step(String name) {
        line("OK  " + name);
    }

    static void fail(String name, Throwable t) {
        String s = str(t);
        if (s.length() > 60) s = s.substring(0, 60);
        line("ERR " + name + ": " + s);
    }

    public void startApp() {
        n = 0;
        line("VODER DIAG");

        try {
            new MenuScreen();
            step("menu");
        } catch (Throwable t) { fail("menu", t); }

        try {
            new AboutScreen();
            step("about");
        } catch (Throwable t) { fail("about", t); }

        try {
            new ShellScreen();
            step("shell");
        } catch (Throwable t) { fail("shell", t); }

        try {
            TetrisScreen ts = new TetrisScreen();
            ts.stop();
            step("tetris");
        } catch (Throwable t) { fail("tetris", t); }

        try {
            javax.microedition.lcdui.Font f =
                javax.microedition.lcdui.Font.getFont(
                    javax.microedition.lcdui.Font.FACE_SYSTEM,
                    javax.microedition.lcdui.Font.STYLE_PLAIN,
                    javax.microedition.lcdui.Font.SIZE_SMALL);
            step("font h=" + f.getHeight());
        } catch (Throwable t) { fail("font", t); }

        try {
            Thread th = new Thread(new DiagTask());
            th.start();
            th.join();
            step("thread");
        } catch (Throwable t) { fail("thread", t); }

        try {
            StringBuffer sb = new StringBuffer();
            sb.append("x");
            sb.append(42);
            step("strbuf " + str(sb));
        } catch (Throwable t) { fail("strbuf", t); }

        try {
            Display.getDisplay(this).setCurrent(new DiagCanvas());
        } catch (Throwable t) { fail("display", t); }
    }

    public void pauseApp() {}

    public void destroyApp(boolean unconditional) {}
}
