package javax.microedition.lcdui;

import javax.microedition.midlet.MIDlet;

public class Display {
    private Display() {}
    public static Display getDisplay(MIDlet m) { return new Display(); }
    public void setCurrent(Displayable d) {}
    public void setCurrent(Alert a, Displayable d) {}
}
