import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;

    class AboutScreen extends Canvas {
        private Font small;
        AboutScreen() {
            VoderMidlet.goFullScreen(this);
            small = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
        }
        protected void paint(Graphics g) {
            int w = getWidth();
            int h = getHeight();
            g.setColor(0x000000);
            g.fillRect(0, 0, w, h);
            g.setColor(0x00AAFF);
            g.setFont(small);
            String[] lines = {
                "VODER OS MINI",
                "",
                "x86_64 hobby kernel",
                "port of the spirit,",
                "not the real kernel :)",
                "",
                "MIT license",
                "github: pristochelovek097",
                "         /voder-os"
            };
            for (int i = 0; i < lines.length; i++) {
                g.drawString(lines[i], w / 2, 10 + i * 13, Graphics.HCENTER | Graphics.TOP);
            }
            g.setColor(0x666666);
            g.drawString("OK = back", w / 2, h - 14, Graphics.HCENTER | Graphics.TOP);
        }
        protected void keyPressed(int keyCode) {
            if (VoderMidlet.actionOf(keyCode) == VoderMidlet.A_FIRE) VoderMidlet.show(VoderMidlet.instance.menu);
        }
    }
