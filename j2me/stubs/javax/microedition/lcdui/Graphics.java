package javax.microedition.lcdui;

public class Graphics {
    public static final int HCENTER = 1;
    public static final int VCENTER = 2;
    public static final int LEFT = 4;
    public static final int RIGHT = 8;
    public static final int TOP = 16;
    public static final int BOTTOM = 32;
    public static final int SOLID = 0;

    public void setColor(int rgb) {}
    public void setGrayScale(int value) {}
    public void setFont(Font font) {}
    public Font getFont() { return new Font(); }
    public void fillRect(int x, int y, int w, int h) {}
    public void drawRect(int x, int y, int w, int h) {}
    public void drawString(String s, int x, int y, int anchor) {}
    public void drawLine(int x1, int y1, int x2, int y2) {}
    public void fillRoundRect(int x, int y, int w, int h, int arcW, int arcH) {}
}
