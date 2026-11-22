import javax.microedition.midlet.MIDlet;
import javax.microedition.lcdui.Display;

/* Minimal diagnostic MIDlet, all classes top level, no '$' in names. */
public class HelloMidlet3 extends MIDlet {
    static HelloMidlet3 self;
    HelloCanvas canvas;

    public HelloMidlet3() {
        self = this;
    }

    public void startApp() {
        canvas = new HelloCanvas();
        Display.getDisplay(this).setCurrent(canvas);
    }

    public void pauseApp() {}

    public void destroyApp(boolean unconditional) {}
}
