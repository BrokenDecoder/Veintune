// Prints what the filters should answer, for compare.blood to be held against.
// Equalizer and volume run lavaplayer's own classes. The other effects are lavadsp's formulas
// (commit 8a1cc76, Apache-2.0) written out here, because its source is not kept in upstream/.
import com.sedmelluq.discord.lavaplayer.filter.FloatPcmAudioFilter;
import com.sedmelluq.discord.lavaplayer.filter.equalizer.Equalizer;
import com.sedmelluq.discord.lavaplayer.filter.volume.PcmVolumeProcessor;
import java.nio.ShortBuffer;

public class Reference {
    static final int FRAMES = 2000;
    static final StringBuilder out = new StringBuilder();

    /** The same made-up sound as in compare.blood. */
    static float[][] input() {
        float[][] pcm = new float[2][FRAMES];
        long seed = 12345;
        for (int i = 0; i < FRAMES; i++) {
            for (int c = 0; c < 2; c++) {
                seed = (seed * 1103515245L + 12345L) % 2147483648L;
                pcm[c][i] = (float) (seed / 65536 - 16384) / 16384f;
            }
        }
        return pcm;
    }

    static void show(String name, float[][] pcm) {
        for (int i = 0; i < FRAMES; i++) {
            for (int c = 0; c < 2; c++) {
                out.append(name).append(' ').append(Integer.toUnsignedString(Float.floatToRawIntBits(pcm[c][i]))).append('\n');
            }
        }
    }

    static float limit(float x) { return Math.max(-1f, Math.min(1f, x)); }

    interface Each { float at(float x); }

    static void each(String name, Each f) {
        float[][] p = input();
        for (float[] a : p) for (int i = 0; i < FRAMES; i++) a[i] = f.at(a[i]);
        show(name, p);
    }

    static void volumeFilter(String name, float volume) {
        float m = volume <= 1.5f ? (float) (Math.tan(volume * 0.79f) * 10000) : 24612 * (volume * 100) / 150;
        each(name, x -> limit(x * m / 10000));
    }

    static void vibrato() {
        float[][] p = input();
        for (float[] a : p) {
            float[] ring = new float[195];
            int w = 0;
            float phase = 0;
            for (int i = 0; i < FRAMES; i++) {
                float dp = 2 * (float) Math.PI * 5.5f / 48000f;
                float value = (float) ((Math.sin(phase) + 1) * 0.5);
                phase += dp;
                while (phase > 2 * Math.PI) phase -= 2 * Math.PI;
                float read = w - 1 - (value * 0.7f * 96 + 3);
                while (read < 0) read += 192;
                while (read >= 192) read -= 192;
                int n = (int) read;
                float x = read - n, y0 = ring[n], y1 = ring[n + 1], y2 = ring[n + 2], y3 = ring[n + 3];
                float c1 = (1f / 2f) * (y2 - y0);
                float c2 = (y0 - (5f / 2f) * y1) + (2f * y2 - (1f / 2f) * y3);
                float c3 = (1f / 2f) * (y3 - y0) + (3f / 2f) * (y1 - y2);
                float in = a[i];
                a[i] = ((c3 * x + c2) * x + c1) * x + y1;
                ring[w] = in;
                if (w < 3) ring[192 + w] = in;
                if (++w == 192) w = 0;
            }
        }
        show("vibrato", p);
    }

    static void swings() {
        float[][] p = input();
        for (float[] a : p) {
            float phase = 0, depth = 0.6f / 2;
            for (int i = 0; i < FRAMES; i++) {
                float mod = (1.0f - depth) + depth * (float) Math.sin(phase);
                phase += 2 * Math.PI / 48000 * 7.3f;
                a[i] = mod * a[i];
            }
        }
        show("tremolo", p);
        p = input();
        double x = 0, step = 1 / (48000 / (0.2 * 2 * Math.PI));
        for (int i = 0; i < FRAMES; i++) {
            double s = Math.sin(x);
            p[0][i] = p[0][i] * (float) (s + 1f) / 2f;
            p[1][i] = p[1][i] * (float) (-s + 1f) / 2f;
            x += step;
        }
        show("rotation", p);
    }

    static void karaoke() {
        float[][] p = input();
        float level = 0.9f, mono = 0.8f, band = 250f, width = 90f, y1 = 0, y2 = 0;
        float c = (float) Math.exp(-2 * Math.PI * width / 48000);
        float b = (float) (-4 * c / (1 + c) * Math.cos(2 * Math.PI * band / 48000));
        float a = (float) (Math.sqrt(1 - b * b / (4 * c)) * (1 - c));
        for (int i = 0; i < FRAMES; i++) {
            float l = p[0][i], r = p[1][i];
            float y = (a * ((l + r) / 2.0f) - b * y1) - c * y2;
            y2 = y1;
            y1 = y;
            float o = y * mono * level;
            p[0][i] = l - (r * level) + o;
            p[1][i] = r - (l * level) + o;
        }
        show("karaoke", p);
    }

    static void mixes() {
        float[][] p = input();
        for (int i = 0; i < FRAMES; i++) {
            float l = p[0][i], r = p[1][i];
            p[0][i] = limit(0.7f * l + 0.4f * r);
            p[1][i] = limit(0.2f * l + 0.9f * r);
        }
        show("mix", p);
        p = input();
        for (float[] a : p) {
            float v = a[0];
            for (int i = 0; i < FRAMES; i++) { v += (a[i] - v) / 20f; a[i] = v; }
        }
        show("lowpass", p);
    }

    static void equalizer() throws Exception {
        float[] gains = new float[15];
        for (int i = 0; i < 15; i++) gains[i] = (i - 5) * 0.05f;
        float[][] p = input();
        new Equalizer(2, new FloatPcmAudioFilter() {
            public void process(float[][] in, int offset, int length) { }
            public void seekPerformed(long a, long b) { }
            public void flush() { }
            public void close() { }
        }, gains).process(p, 0, FRAMES);
        show("equalizer", p);
    }

    /** Only products that fit 32 bits: above that upstream runs over, and the port does not follow. */
    static void volume() {
        for (int percent : new int[] {0, 1, 37, 99, 100, 101, 150, 151, 250, 390}) {
            short[] s = new short[2048];
            for (int i = 0; i < s.length; i++) s[i] = (short) (i * 32 - 32768);
            new PcmVolumeProcessor(100).applyVolume(100, percent, ShortBuffer.wrap(s));
            for (short x : s) out.append("pcm").append(percent).append(' ').append(x).append('\n');
        }
    }

    public static void main(String[] args) throws Exception {
        equalizer();
        volume();
        volumeFilter("volume1", 0.5f);
        volumeFilter("volume2", 1.8f);
        each("distortion", x -> limit(0.1f + 1.3f * (0.2f + (float) Math.sin(x * 1.1f)) * (0.3f + (float) Math.cos(x * 0.9f)) * (0.1f + (float) Math.tan(x * 0.8f))));
        mixes();
        swings();
        karaoke();
        vibrato();
        System.out.print(out);
    }
}
