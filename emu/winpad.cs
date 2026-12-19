using System;
using System.IO;
using System.Runtime.InteropServices;
using System.Threading;

class WinPadBridge {
    [StructLayout(LayoutKind.Sequential)]
    struct JOYINFOEX {
        public int dwSize, dwFlags, dwXpos, dwYpos, dwZpos, dwRpos, dwUpos, dwVpos;
        public uint dwButtons;
        public int dwButtonNumber, dwPOV, dwReserved1, dwReserved2;
    }
    [DllImport("winmm.dll")]
    static extern int joyGetPosEx(int uJoyID, ref JOYINFOEX pji);

    static ushort ReadPad(int id) {
        JOYINFOEX j = new JOYINFOEX();
        j.dwSize = Marshal.SizeOf(typeof(JOYINFOEX));
        j.dwFlags = 0xFF;
        if (joyGetPosEx(id, ref j) != 0) return 0;
        ushort m = 0;
        if (j.dwXpos > 48000) m |= (1 << 0); // Right
        if (j.dwXpos < 16000) m |= (1 << 1); // Left
        if (j.dwYpos > 48000) m |= (1 << 2); // Down
        if (j.dwYpos < 16000) m |= (1 << 3); // Up
        if (j.dwPOV != 65535 && j.dwPOV >= 0) {
            int p = j.dwPOV / 100;
            if (p >= 315 || p <= 45)  m |= (1 << 3);
            if (p >= 45  && p <= 135) m |= (1 << 0);
            if (p >= 135 && p <= 225) m |= (1 << 2);
            if (p >= 225 && p <= 315) m |= (1 << 1);
        }
        uint b = j.dwButtons;
        if ((b & (1 << 0)) != 0) m |= (1 << 4);  // A / Fire1
        if ((b & (1 << 1)) != 0) m |= (1 << 5);  // B / Fire2
        if ((b & (1 << 2)) != 0) m |= (1 << 12); // C (6-btn)
        if ((b & (1 << 3)) != 0) m |= (1 << 6);  // X / Fire3
        if ((b & (1 << 4)) != 0) m |= (1 << 7);  // Y / Fire4
        if ((b & (1 << 5)) != 0) m |= (1 << 13); // Z (6-btn)
        if ((b & (1 << 6)) != 0) m |= (1 << 10); // L
        if ((b & (1 << 7)) != 0) m |= (1 << 11); // R
        if ((b & (1 << 8)) != 0) m |= (1 << 9);  // Select / Mode
        if ((b & (1 << 9)) != 0) m |= (1 << 8);  // Start
        return m;
    }

    static void Main(string[] args) {
        string outPath = args.Length > 0 ? args[0] : "winpad.bin";
        byte[] buf = new byte[4];
        while (true) {
            ushort p0 = ReadPad(0);
            ushort p1 = ReadPad(1);
            buf[0] = (byte)(p0 >> 8); buf[1] = (byte)(p0 & 0xFF);
            buf[2] = (byte)(p1 >> 8); buf[3] = (byte)(p1 & 0xFF);
            try { File.WriteAllBytes(outPath, buf); } catch {}
            Thread.Sleep(16);
        }
    }
}
