// SPDX-License-Identifier: GPL-3.0-or-later
import java.io.IOException;
import java.io.InputStream;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.file.Files;
import java.nio.file.LinkOption;
import java.nio.file.Path;
import java.nio.file.StandardOpenOption;

/**
 * Dependency-free read-only bridge component for an explicitly authorized
 * 1.20.1 client integration. Not a game mod or loader. Drive poll() on an
 * I/O thread using a snapshot captured by the actual client on its own thread.
 */
public final class WorldMailboxClient {
    private static final int SIZE = 48, HELLO = 1, WELCOME = 2, REQUEST = 3, OBSERVATION = 4;
    public record Observation(int x, int y, int z, int flags) {
        public Observation { if ((flags & ~3) != 0) throw new IllegalArgumentException("flags"); }
        public static Observation fromBlocks(double x,double y,double z,boolean grounded,boolean alive) {
            return new Observation(milli(x),milli(y),milli(z),(grounded?1:0)|(alive?2:0));
        }
        private static int milli(double v) {
            double scaled=Math.rint(v*1000.0);
            if (!Double.isFinite(scaled)||scaled<Integer.MIN_VALUE||scaled>Integer.MAX_VALUE)
                throw new IllegalArgumentException("coordinate outside v1 range");
            return (int)scaled;
        }
    }
    @FunctionalInterface public interface ObservationSource { Observation latest(); }
    private record Message(int kind,long session,long tick,Observation data) {}
    private final Path dir;
    private final long session;
    private boolean begun, welcomed, failed;
    private long last, pending;
    private byte[] outbound;

    public WorldMailboxClient(Path dir,long session) throws IOException {
        if (session==0||!dir.isAbsolute()||!Files.isDirectory(dir,LinkOption.NOFOLLOW_LINKS)
            ||!dir.getFileName().toString().equals("mk-world-"+Long.toUnsignedString(session)))
            throw new IOException("Invalid explicit session directory");
        this.dir=dir;this.session=session;
    }
    private void checkDir() throws IOException {
        if(!Files.isDirectory(dir,LinkOption.NOFOLLOW_LINKS))throw new IOException("Mailbox unavailable");
    }
    private static byte[] encode(int kind,long session,long tick,Observation d) {
        return ByteBuffer.allocate(SIZE).order(ByteOrder.LITTLE_ENDIAN)
            .put((byte)'M').put((byte)'K').put((byte)'W').put((byte)'B')
            .putShort((short)1).put((byte)kind).put((byte)0)
            .putShort((short)1).putShort((short)20).putShort((short)1).putShort((short)0)
            .putLong(session).putLong(tick).putInt(d.x()).putInt(d.y()).putInt(d.z()).putInt(d.flags()).array();
    }
    private static Message decode(byte[] b) throws IOException {
        if(b.length!=SIZE)throw new IOException("Invalid frame size");
        ByteBuffer r=ByteBuffer.wrap(b).order(ByteOrder.LITTLE_ENDIAN);
        if(r.get()!='M'||r.get()!='K'||r.get()!='W'||r.get()!='B'||r.getShort()!=1)
            throw new IOException("Invalid signature/version");
        int kind=Byte.toUnsignedInt(r.get());
        if(r.get()!=0||r.getShort()!=1||r.getShort()!=20||r.getShort()!=1||r.getShort()!=0)
            throw new IOException("Invalid client version/reserved field");
        long session=r.getLong(),tick=r.getLong();
        int x=r.getInt(),y=r.getInt(),z=r.getInt(),flags=r.getInt();
        if(session==0||(kind!=WELCOME&&kind!=REQUEST)||((kind==WELCOME)!=(tick==0))
          ||x!=0||y!=0||z!=0||flags!=0)throw new IOException("Invalid host frame");
        return new Message(kind,session,tick,new Observation(x,y,z,flags));
    }
    private boolean publish(byte[] frame) throws IOException {
        checkDir();
        Path target=dir.resolve("client.frame"),stage=dir.resolve("client.frame.stage");
        if(Files.exists(target,LinkOption.NOFOLLOW_LINKS))return false;
        Files.createDirectory(stage);
        Path temp=stage.resolve("frame");
        try {
            Files.write(temp,frame,StandardOpenOption.CREATE_NEW,StandardOpenOption.WRITE);
            Files.createLink(target,temp); // atomic no-clobber, local FS must support hard links
        } finally {
            Files.deleteIfExists(temp);
            Files.deleteIfExists(stage);
        }
        return true;
    }
    private byte[] receive() throws IOException {
        checkDir();
        Path p=dir.resolve("host.frame");
        if(!Files.exists(p,LinkOption.NOFOLLOW_LINKS))return null;
        if(!Files.isRegularFile(p,LinkOption.NOFOLLOW_LINKS)||Files.size(p)!=SIZE)
            throw new IOException("Invalid host file entry");
        byte[] b;
        try(InputStream in=Files.newInputStream(p)){b=in.readNBytes(SIZE+1);}
        if(b.length!=SIZE)throw new IOException("Invalid host file length");
        Files.delete(p);
        return b;
    }
    public void begin() throws IOException {
        if(begun||failed)throw new IOException("Session cannot be reused");
        try {
            if(!publish(encode(HELLO,session,0,new Observation(0,0,0,0))))
                throw new IOException("Client slot already occupied");
            begun=true;
        } catch(IOException|RuntimeException e){failed=true;throw e;}
    }
    /** Returns true only when a new observation has been published. A null
     * snapshot means wait, never fabricate a player or zero observation. */
    public boolean poll(ObservationSource source) throws IOException {
        if(!begun||failed)throw new IOException("Session not active");
        try {
            if(pending==0) {
                byte[] frame=receive();
                if(frame==null)return false;
                Message m=decode(frame);
                if(m.session()!=session)throw new IOException("Wrong session");
                if(!welcomed){
                    if(m.kind()!=WELCOME)throw new IOException("Expected Welcome");
                    welcomed=true;return false;
                }
                if(m.kind()!=REQUEST||Long.compareUnsigned(m.tick(),last)<=0
                    ||(last!=0&&m.tick()!=last+1))throw new IOException("Unexpected tick");
                pending=m.tick();
            }
            if(outbound==null) {
                Observation d=source.latest();
                if(d==null)return false;
                outbound=encode(OBSERVATION,session,pending,d);
            }
            if(!publish(outbound))return false;
            last=pending;pending=0;outbound=null;return true;
        } catch(IOException|RuntimeException e){failed=true;throw e;}
    }
    public boolean welcomed(){return welcomed;}
    public void close(){failed=true;outbound=null;pending=0;}

    // Explicit synthetic integration fixture; no Minecraft classes or assets.
    public static void main(String[] args) throws Exception {
        if(args.length!=3||!args[0].equals("--fixture"))throw new IllegalArgumentException("--fixture <session-dir> <unsigned-session>");
        WorldMailboxClient client=new WorldMailboxClient(Path.of(args[1]),Long.parseUnsignedLong(args[2]));
        client.begin();
        int n=0;long deadline=System.nanoTime()+12_000_000_000L;
        while(n<2&&System.nanoTime()<deadline) {
            final int i=n;
            if(client.poll(()->i==0?Observation.fromBlocks(1.25,-2,3.5,true,true):new Observation(-7,8,9,2)))n++;
            Thread.sleep(5);
        }
        if(n!=2)throw new IOException("Fixture timed out");
        System.out.println("PASS: Java adapter sent 2 observations");
    }
}
