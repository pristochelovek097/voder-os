import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Graphics;

public class DiagCanvas extends Canvas {
    protected void paint(Graphics g) {
        int w = getWidth();
        int h = getHeight();
        g.setColor(0x000000);
        g.fillRect(0, 0, w, h);
        g.setColor(0x00FF00);
        int y = 2;
        for (int i = 0; i < DiagMidlet.n && i < DiagMidlet.log.length; i++) {
            if (y + 10 > h) break;
            g.drawString(DiagMidlet.log[i], 2, y, Graphics.LEFT | Graphics.TOP);
            y += 11;
        }
    }

    protected void keyPressed(int keyCode) {
        /* ignore */
    }
}
