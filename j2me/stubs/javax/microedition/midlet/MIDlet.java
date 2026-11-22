package javax.microedition.midlet;

/* Minimal compile-time stub. The real implementation comes from the phone. */
public abstract class MIDlet {
    protected MIDlet() {}
    public abstract void startApp();
    public abstract void pauseApp();
    public abstract void destroyApp(boolean unconditional);
    public final void notifyDestroyed() {}
    public final String getAppProperty(String key) { return null; }
}
