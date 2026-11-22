public class DiagTask implements Runnable {
    static boolean done = false;

    public void run() {
        done = true;
    }
}
