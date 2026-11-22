import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Graphics;

/* No Font.getFont(), no nested class: the most boring Canvas possible. */
public class HelloCanvas extends Canvas {
    protected void paint(Graphics g) {
        g.setColor(0x000000);
        g.fillRect(0, 0, getWidth(), getHeight());
        g.setColor(0x00FF00);
        g.drawString("HELLO VODER", 6, 20, Graphics.LEFT | Graphics.TOP);
        g.drawString("Java ME works", 6, 40, Graphics.LEFT | Graphics.TOP);
    }

    protected void keyPressed(int keyCode) {
        /* deliberately empty */
    }
}
