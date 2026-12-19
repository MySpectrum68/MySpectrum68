using System;
using System.Runtime.InteropServices;

class PadDiag {
    [StructLayout(LayoutKind.Sequential)]
    struct XINPUT_GAMEPAD { public ushort wButtons; public byte bLeftTrigger, bRightTrigger; public short sThumbLX, sThumbLY, sThumbRX, sThumbRY; }
    [StructLayout(LayoutKind.Sequential)]
    struct XINPUT_STATE { public uint dwPacketNumber; public XINPUT_GAMEPAD Gamepad; }
    [DllImport("xinput1_4.dll", EntryPoint = "XInputGetState")]
    static extern uint XInputGetState(uint dwUserIndex, ref XINPUT_STATE pState);

    [StructLayout(LayoutKind.Sequential)]
    struct JOYINFOEX { public uint dwSize, dwFlags, dwXpos, dwYpos, dwZpos, dwRpos, dwUpos, dwVpos, dwButtons, dwButtonNumber, dwPOV, dwReserved1, dwReserved2; }
    [DllImport("winmm.dll")]
    static extern uint joyGetPosEx(uint uJoyID, ref JOYINFOEX pji);

    static void Main() {
        for (uint i = 0; i < 4; i++) {
            XINPUT_STATE st = new XINPUT_STATE();
            uint r = XInputGetState(i, ref st);
            Console.WriteLine("XInput[" + i + "] ret=" + r + " btn=0x" + st.Gamepad.wButtons.ToString("X4") + " LX=" + st.Gamepad.sThumbLX + " LY=" + st.Gamepad.sThumbLY);
        }
        for (uint i = 0; i < 8; i++) {
            JOYINFOEX ji = new JOYINFOEX();
            ji.dwSize = (uint)Marshal.SizeOf(typeof(JOYINFOEX));
            ji.dwFlags = 0x00FF;
            uint r = joyGetPosEx(i, ref ji);
            if (r == 0)
                Console.WriteLine("WinMM[" + i + "] X=" + ji.dwXpos + " Y=" + ji.dwYpos + " POV=" + ji.dwPOV + " BTN=0x" + ji.dwButtons.ToString("X"));
        }
    }
}
