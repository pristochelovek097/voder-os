import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;

    class MenuScreen extends Canvas {
        private final String[] items = { "TETRIS", "VODER SHELL", "ABOUT" };
        private int sel = 0;
        private Font small;

        MenuScreen() {
            VoderMidlet.goFullScreen(this);
            small = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
        }

        void stop() {}

        protected void paint(Graphics g) {
            int w = getWidth();
            int h = getHeight();
            g.setColor(0x000000);
            g.fillRect(0, 0, w, h);

            g.setColor(0x00AAFF);
            g.setFont(small);
            g.drawString("VODER OS", w / 2, 6, Graphics.HCENTER | Graphics.TOP);

            g.setColor(0x555555);
            g.fillRect(8, 20, w - 16, 1);

            for (int i = 0; i < items.length; i++) {
                int y = 32 + i * 18;
                if (i == sel) {
                    g.setColor(0x004488);
                    g.fillRect(6, y - 2, w - 12, 15);
                    g.setColor(0xFFFFFF);
                } else {
                    g.setColor(0xAAAAAA);
                }
                g.drawString(items[i], w / 2, y, Graphics.HCENTER | Graphics.TOP);
            }

            g.setColor(0x666666);
            g.drawString("UP/DOWN select", w / 2, h - 26, Graphics.HCENTER | Graphics.TOP);
            g.drawString("OK = launch", w / 2, h - 14, Graphics.HCENTER | Graphics.TOP);
            g.setColor(0x00FF00);
            g.drawString(VoderMidlet.cat("key ", VoderMidlet.lastKey), 2, 2, Graphics.LEFT | Graphics.TOP);
        }

        protected void keyPressed(int keyCode) {
            VoderMidlet.lastKey = keyCode;
            int a = VoderMidlet.actionOf(keyCode);
            if (a == VoderMidlet.A_UP) {
                sel--;
                if (sel < 0) sel = items.length - 1;
            } else if (a == VoderMidlet.A_DOWN) {
                sel++;
                if (sel >= items.length) sel = 0;
            } else if (a == VoderMidlet.A_FIRE) {
                if (sel == 0) VoderMidlet.show(new TetrisScreen());
                else if (sel == 1) VoderMidlet.show(new ShellScreen());
                else VoderMidlet.show(new AboutScreen());
                return;
            }
            repaint();
        }
    }
