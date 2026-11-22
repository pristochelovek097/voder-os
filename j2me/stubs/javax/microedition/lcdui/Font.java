package javax.microedition.lcdui;

public class Font {
    public static final int FACE_SYSTEM = 0;
    public static final int STYLE_PLAIN = 0;
    public static final int STYLE_BOLD = 1;
    public static final int SIZE_SMALL = 0;
    public static final int SIZE_MEDIUM = 1;
    public static final int SIZE_LARGE = 2;

    public static Font getFont(int face, int style, int size) { return new Font(); }
    public int getHeight() { return 10; }
    public int stringWidth(String s) { return s == null ? 0 : s.length() * 6; }
}
