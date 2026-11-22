import javax.microedition.lcdui.Canvas;
import javax.microedition.lcdui.Font;
import javax.microedition.lcdui.Graphics;

class TetrisScreen extends Canvas implements Runnable {
    private static final int BW = 10;
    private static final int BH = 18;

    /* palette: 0 = empty, 1..7 = pieces */
    private static final int[] COLORS = {
        0x000000,
        0x22E3FF, /* I cyan   */
        0xFFD433, /* O yellow */
        0xB86BFF, /* T purple */
        0x4CE07A, /* S green  */
        0xFF5C5C, /* Z red    */
        0x5C8CFF, /* J blue   */
        0xFFA23D  /* L orange */
    };

    private static final int BG = 0x0A0C11;
    private static final int PANEL = 0x151922;
    private static final int GRID = 0x1E2430;
    private static final int ACCENT = 0x22E3FF;
    private static final int TEXT = 0xE8ECF2;
    private static final int DIM = 0x77808F;

    private int[] board = new int[BW * BH];
    private int[][] shapes = new int[7][];
    private int piece, rot, px, py;
    private int score, lines, level;
    private boolean running = true;
    private boolean gameOver = false;
    private Thread thread;
    private Font small;
    private Font tiny;
    private Font bold;

    TetrisScreen() {
        VoderMidlet.goFullScreen(this);
        small = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
        tiny = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_PLAIN, Font.SIZE_SMALL);
        bold = Font.getFont(Font.FACE_SYSTEM, Font.STYLE_BOLD, Font.SIZE_SMALL);
        buildShapes();
        spawn();
        thread = new Thread(this);
        thread.start();
    }

    void stop() { running = false; }

    /* ---------------- piece tables ---------------- */
    private void buildShapes() {
        String[] defs = {
            "....|####|....|....", /* I */
            "....|.##.|.##.|....", /* O */
            "....|.#..|###.|....", /* T */
            "....|..##|##..|....", /* S */
            "....|##..|.##.|....", /* Z */
            "....|#...|###.|....", /* J */
            "....|..#.|###.|...."  /* L */
        };
        for (int p = 0; p < 7; p++) {
            int[][] r = new int[4][16];
            String[] rows = split(defs[p], '|');
            for (int y = 0; y < 4; y++) {
                String row = rows[y];
                for (int x = 0; x < 4; x++) {
                    if (row.charAt(x) == '#') r[0][y * 4 + x] = p + 1;
                }
            }
            for (int k = 1; k < 4; k++) {
                for (int y = 0; y < 4; y++) {
                    for (int x = 0; x < 4; x++) {
                        r[k][y * 4 + x] = r[k - 1][(3 - x) * 4 + y];
                    }
                }
            }
            shapes[p] = new int[64];
            for (int k = 0; k < 4; k++) {
                for (int i = 0; i < 16; i++) shapes[p][k * 16 + i] = r[k][i];
            }
        }
    }

    private static String[] split(String s, char c) {
        String[] out = new String[8];
        int n = 0, start = 0;
        for (int i = 0; i < s.length(); i++) {
            if (s.charAt(i) == c) {
                out[n++] = s.substring(start, i);
                start = i + 1;
            }
        }
        out[n++] = s.substring(start);
        String[] res = new String[n];
        for (int i = 0; i < n; i++) res[i] = out[i];
        return res;
    }

    /* ---------------- game logic ---------------- */
    private void spawn() {
        piece = VoderMidlet.rand7();
        rot = 0;
        px = 3;
        py = 0;
        if (!fits(px, py, rot)) {
            gameOver = true;
            running = false;
        }
    }

    private boolean fits(int nx, int ny, int nr) {
        int base = nr * 16;
        for (int i = 0; i < 16; i++) {
            if (shapes[piece][base + i] == 0) continue;
            int x = nx + (i % 4);
            int y = ny + (i / 4);
            if (x < 0 || x >= BW || y >= BH) return false;
            if (y >= 0 && board[y * BW + x] != 0) return false;
        }
        return true;
    }

    private void lock() {
        int base = rot * 16;
        for (int i = 0; i < 16; i++) {
            if (shapes[piece][base + i] == 0) continue;
            int x = px + (i % 4);
            int y = py + (i / 4);
            if (y >= 0 && y < BH && x >= 0 && x < BW) board[y * BW + x] = piece + 1;
        }
        int cleared = 0;
        for (int y = 0; y < BH; y++) {
            boolean full = true;
            for (int x = 0; x < BW; x++) if (board[y * BW + x] == 0) full = false;
            if (full) {
                cleared++;
                for (int yy = y; yy > 0; yy--) {
                    for (int x = 0; x < BW; x++) board[yy * BW + x] = board[(yy - 1) * BW + x];
                }
                for (int x = 0; x < BW; x++) board[x] = 0;
                y--;
            }
        }
        lines += cleared;
        score += cleared * 100 * (cleared + 1) / 2;
        level = lines / 10;
        spawn();
    }

    private void dropOne() {
        if (fits(px, py + 1, rot)) py++;
        else lock();
        repaint();
    }

    private int ghostY() {
        int y = py;
        while (fits(px, y + 1, rot)) y++;
        return y;
    }

    private void rotate() {
        int nr = (rot + 1) & 3;
        int[] kicks = {0, -1, 1, -2, 2};
        for (int i = 0; i < kicks.length; i++) {
            if (fits(px + kicks[i], py, nr)) {
                px += kicks[i];
                rot = nr;
                return;
            }
        }
    }

    public void run() {
        while (running) {
            try {
                int delay = 430 - level * 35;
                if (delay < 90) delay = 90;
                Thread.sleep(delay);
            } catch (InterruptedException e) {
                return;
            }
            if (!gameOver) dropOne();
        }
    }

    /* ---------------- drawing ---------------- */
    private int colorOf(int v) {
        if (v < 0 || v >= COLORS.length) return 0x888888;
        return COLORS[v];
    }

    private static int mix(int c, int with, int amount) {
        int r = ((c >> 16) & 0xFF) * (16 - amount) / 16 + ((with >> 16) & 0xFF) * amount / 16;
        int g = ((c >> 8) & 0xFF) * (16 - amount) / 16 + ((with >> 8) & 0xFF) * amount / 16;
        int b = (c & 0xFF) * (16 - amount) / 16 + (with & 0xFF) * amount / 16;
        return (r << 16) | (g << 8) | b;
    }

    private void block(Graphics g, int x, int y, int s, int v) {
        int c = colorOf(v);
        g.setColor(c);
        g.fillRect(x + 1, y + 1, s - 2, s - 2);
        g.setColor(mix(c, 0xFFFFFF, 7));
        g.fillRect(x + 1, y + 1, s - 2, 1);
        g.fillRect(x + 1, y + 1, 1, s - 2);
        g.setColor(mix(c, 0x000000, 8));
        g.fillRect(x + 1, y + s - 2, s - 2, 1);
        g.fillRect(x + s - 2, y + 1, 1, s - 2);
    }

    private void ghostBlock(Graphics g, int x, int y, int s, int v) {
        int c = mix(colorOf(v), BG, 9);
        g.setColor(c);
        g.drawRect(x + 1, y + 1, s - 2, s - 2);
    }

    protected void paint(Graphics g) {
        int w = getWidth();
        int h = getHeight();
        g.setColor(BG);
        g.fillRect(0, 0, w, h);

        boolean wide = w >= 180;
        int header = 20;
        int footer = 12;
        int reserved = wide ? 78 : 10;
        int cell = VoderMidlet.minOf((w - reserved) / BW, (h - header - footer) / BH);
        if (cell < 3) cell = 3;

        int fw = BW * cell;
        int fh = BH * cell;
        int fx = wide ? 5 : (w - fw) / 2;
        int fy = header + VoderMidlet.minOf(2, (h - header - footer - fh) / 2);

        /* header */
        g.setFont(bold);
        g.setColor(ACCENT);
        g.drawString("TETRIS", 6, 4, Graphics.LEFT | Graphics.TOP);
        g.setFont(small);
        g.setColor(TEXT);
        g.drawString("SCORE " + score, w - 6, 4, Graphics.RIGHT | Graphics.TOP);

        /* playfield */
        g.setColor(0x05070A);
        g.fillRect(fx - 1, fy - 1, fw + 2, fh + 2);
        g.setColor(GRID);
        for (int x = 1; x < BW; x++) g.fillRect(fx + x * cell, fy, 1, fh);
        for (int y = 1; y < BH; y++) g.fillRect(fx, fy + y * cell, fw, 1);
        g.setColor(mix(ACCENT, BG, 10));
        g.drawRect(fx - 1, fy - 1, fw + 2, fh + 2);

        for (int y = 0; y < BH; y++) {
            for (int x = 0; x < BW; x++) {
                int v = board[y * BW + x];
                if (v != 0) block(g, fx + x * cell, fy + y * cell, cell, v);
            }
        }

        if (!gameOver) {
            int gy = ghostY();
            int base = rot * 16;
            for (int i = 0; i < 16; i++) {
                if (shapes[piece][base + i] == 0) continue;
                int x = px + (i % 4);
                int y = gy + (i / 4);
                if (y >= 0 && y != py) ghostBlock(g, fx + x * cell, fy + y * cell, cell, piece + 1);
            }
            for (int i = 0; i < 16; i++) {
                if (shapes[piece][base + i] == 0) continue;
                int x = px + (i % 4);
                int y = py + (i / 4);
                if (y >= 0) block(g, fx + x * cell, fy + y * cell, cell, piece + 1);
            }
        }

        if (wide) {
            int sx = fx + fw + 7;
            int sw = w - sx - 5;
            int pc = VoderMidlet.minOf(sw / 4, cell - 1);
            if (pc < 4) pc = 4;

            g.setFont(tiny);
            g.setColor(DIM);
            g.drawString("NEXT", sx, fy, Graphics.LEFT | Graphics.TOP);

            int boxY = fy + 11;
            int boxW = 4 * pc + 4;
            g.setColor(PANEL);
            g.fillRect(sx, boxY, boxW, 4 * pc + 4);
            g.setColor(GRID);
            g.drawRect(sx, boxY, boxW, 4 * pc + 4);
            int next = (piece + 1) % 7;
            for (int i = 0; i < 16; i++) {
                if (shapes[next][i] == 0) continue;
                block(g, sx + 2 + (i % 4) * pc, boxY + 2 + (i / 4) * pc, pc, next + 1);
            }

            int ty = boxY + 4 * pc + 12;
            g.setColor(DIM);
            g.drawString("LEVEL", sx, ty, Graphics.LEFT | Graphics.TOP);
            g.setColor(TEXT);
            g.setFont(bold);
            g.drawString("" + (level + 1), sx, ty + 10, Graphics.LEFT | Graphics.TOP);

            g.setFont(tiny);
            g.setColor(DIM);
            g.drawString("LINES", sx, ty + 26, Graphics.LEFT | Graphics.TOP);
            g.setColor(TEXT);
            g.setFont(bold);
            g.drawString("" + lines, sx, ty + 36, Graphics.LEFT | Graphics.TOP);
        }

        g.setFont(tiny);
        g.setColor(DIM);
        g.drawString("4/6 move  8 drop  1/3 turn", w / 2, h - 10,
                     Graphics.HCENTER | Graphics.TOP);

        if (gameOver) {
            g.setColor(0x0A0C11);
            g.fillRect(0, h / 2 - 26, w, 56);
            g.setColor(0xFF5C5C);
            g.drawRect(4, h / 2 - 24, w - 9, 52);
            g.setFont(bold);
            g.setColor(0xFF5C5C);
            g.drawString("GAME OVER", w / 2, h / 2 - 18, Graphics.HCENTER | Graphics.TOP);
            g.setFont(small);
            g.setColor(TEXT);
            g.drawString("score " + score, w / 2, h / 2 + 1, Graphics.HCENTER | Graphics.TOP);
            g.setColor(DIM);
            g.drawString("OK = menu", w / 2, h / 2 + 15, Graphics.HCENTER | Graphics.TOP);
        }
    }

    /* ---------------- input ---------------- */
    protected void keyPressed(int keyCode) {
        VoderMidlet.lastKey = keyCode;
        int a = VoderMidlet.actionOf(keyCode);
        if (gameOver) {
            if (a == VoderMidlet.A_FIRE) VoderMidlet.show(VoderMidlet.instance.menu);
            return;
        }
        if (a == VoderMidlet.A_LEFT && fits(px - 1, py, rot)) px--;
        else if (a == VoderMidlet.A_RIGHT && fits(px + 1, py, rot)) px++;
        else if (a == VoderMidlet.A_DOWN) dropOne();
        else if (a == VoderMidlet.A_UP || a == VoderMidlet.A_ROT) rotate();
        else if (keyCode == 55 || keyCode == 57) {
            while (fits(px, py + 1, rot)) py++;
            lock();
        } else if (a == VoderMidlet.A_FIRE) {
            running = false;
            VoderMidlet.show(VoderMidlet.instance.menu);
            return;
        }
        repaint();
    }
}
