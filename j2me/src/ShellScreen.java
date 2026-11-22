import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;

    class ShellScreen extends Canvas {
        private final String[] commands = {
            "help", "ls", "cat /proc/smp", "cat /proc/security",
            "uname", "ps", "fractal", "exit"
        };
        private final String[] lines = new String[18];
        private int count = 0;
        private int sel = 0;
        private Font small;

        ShellScreen() {
            VoderMidlet.goFullScreen(this);
            small = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
            add("VoderOS 1.0-GENERIC amd64");
            add("[BOOT] kernel entered");
            add("[CPU] NX/DEP enabled");
            add("[SMP] CPUs online: 1");
            add("");
            add("Welcome to Voder OS.");
            add("root@voder:/# ");
        }

        private void add(String s) {
            for (int i = 0; i < lines.length - 1; i++) lines[i] = lines[i + 1];
            lines[lines.length - 1] = s;
            count++;
        }

        private void execute(String cmd) {
            add(VoderMidlet.cat("root@voder:/# ", cmd));
            if (cmd.equals("help")) {
                add("help ls ps cat uname uptime clear exit");
            } else if (cmd.equals("ls")) {
                add("dev  tmp  proc  bin");
            } else if (cmd.equals("cat /proc/smp")) {
                add("CPUsOnline: 1");
                add("cpu0: lapic=0 online=1");
            } else if (cmd.equals("cat /proc/security")) {
                add("NX/DEP: enabled");
                add("ASLR: enabled");
                add("W^X: enforced");
            } else if (cmd.equals("uname")) {
                add("VoderOS 1.0 amd64");
            } else if (cmd.equals("ps")) {
                add("PID  STATE    NAME");
                add("1    RUNNING  init");
                add("2    READY    bash");
            } else if (cmd.equals("fractal")) {
                add("=== Mandelbrot ===");
                add("####****....####");
                add("###**......**###");
                add("##**..####..**##");
                add("###**......**###");
                add("####****....####");
            } else if (cmd.equals("exit")) {
                VoderMidlet.show(VoderMidlet.instance.menu);
                return;
            }
            add("");
            add("root@voder:/# ");
        }

        protected void paint(Graphics g) {
            int w = getWidth();
            int h = getHeight();
            g.setColor(0x000000);
            g.fillRect(0, 0, w, h);
            g.setFont(small);
            g.setColor(0x00FF00);
            int y = 2;
            for (int i = 0; i < lines.length; i++) {
                if (lines[i] != null) g.drawString(lines[i], 2, y, Graphics.LEFT | Graphics.TOP);
                y += 12;
            }
            int selY = h - 26;
            g.setColor(0x004488);
            g.fillRect(0, selY, w, 14);
            g.setColor(0xFFFFFF);
            g.drawString(VoderMidlet.cat("> ", commands[sel]), 2, selY + 1, Graphics.LEFT | Graphics.TOP);
            g.setColor(0x666666);
            g.drawString("UP/DOWN cmd, OK run", w / 2, h - 11, Graphics.HCENTER | Graphics.TOP);
        }

        protected void keyPressed(int keyCode) {
            VoderMidlet.lastKey = keyCode;
            int a = VoderMidlet.actionOf(keyCode);
            if (a == VoderMidlet.A_UP) {
                sel--;
                if (sel < 0) sel = commands.length - 1;
                repaint();
            } else if (a == VoderMidlet.A_DOWN) {
                sel++;
                if (sel >= commands.length) sel = 0;
                repaint();
            } else if (a == VoderMidlet.A_FIRE) {
                execute(commands[sel]);
                repaint();
            } else if (a == VoderMidlet.A_ROT) {
                VoderMidlet.show(VoderMidlet.instance.menu);
            }
        }
    }
