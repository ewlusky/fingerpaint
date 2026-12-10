// vport: makes a virtual MIDI port with teVirtualMIDI (the driver that loopMIDI installs) and sends to it what it reads
// on stdin. The bridge starts it; other apps (the VIBE Playground in Chrome, a DAW) then see an input named after it.
// SPDX-License-Identifier: MIT - Copyright (c) 2026 Evan (ewlusky).
//
//   vport.exe "iPhone Pad"     each stdin line is one MIDI message in hex ("903c64")
//
// Prints "OK <driver version>" once the port is open, "ERR <code> <what went wrong>" if it is not. Closes the port and
// stops when stdin closes. Written for the C# 5 compiler that comes with Windows (.NET Framework 4).
using System;
using System.IO;
using System.Runtime.InteropServices;

static class VPort
{
    const uint TE_VM_FLAGS_PARSE_TX = 2;              // the driver checks each message we send
    const uint TE_VM_FLAGS_INSTANTIATE_TX_ONLY = 8;   // only the side other apps read from (no MIDI comes back)

    [UnmanagedFunctionPointer(CallingConvention.StdCall)]
    delegate void MidiDataCallback(IntPtr port, IntPtr data, uint length, IntPtr instance);

    [DllImport("teVirtualMIDI64.dll", EntryPoint = "virtualMIDICreatePortEx2", CharSet = CharSet.Unicode,
               SetLastError = true, CallingConvention = CallingConvention.StdCall)]
    static extern IntPtr CreatePortEx2(string portName, MidiDataCallback callback, IntPtr instance, uint maxSysexLength, uint flags);

    [DllImport("teVirtualMIDI64.dll", EntryPoint = "virtualMIDIClosePort", SetLastError = true,
               CallingConvention = CallingConvention.StdCall)]
    static extern void ClosePort(IntPtr port);

    [DllImport("teVirtualMIDI64.dll", EntryPoint = "virtualMIDISendData", SetLastError = true,
               CallingConvention = CallingConvention.StdCall)]
    [return: MarshalAs(UnmanagedType.Bool)]
    static extern bool SendData(IntPtr port, byte[] data, uint length);

    [DllImport("teVirtualMIDI64.dll", EntryPoint = "virtualMIDIGetDriverVersion", CharSet = CharSet.Unicode,
               CallingConvention = CallingConvention.StdCall)]
    static extern IntPtr GetDriverVersion(out ushort major, out ushort minor, out ushort release, out ushort build);

    static MidiDataCallback keep;                     // held here so the garbage collector never frees it

    static int Main(string[] args)
    {
        string name = args.Length > 0 ? args[0] : "iPhone Pad";
        Console.Out.NewLine = "\n";
        IntPtr port;
        string version = "teVirtualMIDI";
        try {
            ushort a, b, c, d;
            GetDriverVersion(out a, out b, out c, out d);
            version = String.Format("teVirtualMIDI driver {0}.{1}.{2}.{3}", a, b, c, d);
            keep = new MidiDataCallback(OnData);
            port = CreatePortEx2(name, keep, IntPtr.Zero, 65535, TE_VM_FLAGS_PARSE_TX | TE_VM_FLAGS_INSTANTIATE_TX_ONLY);
        } catch (DllNotFoundException) {
            Say("ERR 126 teVirtualMIDI64.dll is missing: install loopMIDI (tobias-erichsen.de) once, it brings the driver");
            return 2;
        } catch (Exception e) {
            Say("ERR 0 " + e.GetType().Name + ": " + e.Message);
            return 2;
        }
        if (port == IntPtr.Zero) {
            int err = Marshal.GetLastWin32Error();
            Say("ERR " + err + " " + Explain(err));
            return 1;
        }
        Say("OK " + version);
        TextReader input = Console.In;
        string line;
        int failures = 0;
        while ((line = input.ReadLine()) != null) {
            line = line.Trim();
            int n = line.Length / 2;
            if (n < 1 || n > 4096) continue;
            byte[] msg = new byte[n];
            bool ok = true;
            for (int i = 0; i < n && ok; i++) {
                int hi = Hex(line[2 * i]), lo = Hex(line[2 * i + 1]);
                if (hi < 0 || lo < 0) ok = false; else msg[i] = (byte)((hi << 4) | lo);
            }
            if (!ok) continue;
            if (!SendData(port, msg, (uint)n) && failures++ < 5)
                Say("WARN " + Marshal.GetLastWin32Error() + " a message did not go out");
        }
        ClosePort(port);
        return 0;
    }

    static void OnData(IntPtr port, IntPtr data, uint length, IntPtr instance) { }

    static void Say(string s) { Console.WriteLine(s); Console.Out.Flush(); }

    static int Hex(char c)
    {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
    }

    static string Explain(int err)
    {
        switch (err) {
            case 2: case 3: return "the teVirtualMIDI driver is not installed or not running (install loopMIDI once)";
            case 183: case 1379: return "a MIDI port with this name exists already (the bridge running twice, or a loopMIDI port of the same name)";
            case 1306: return "the teVirtualMIDI driver and DLL do not match (update loopMIDI)";
            case 123: return "the port name is not allowed";
            case 69: return "too many virtual ports are open";
            case 5: return "access denied";
            default: return "could not make the port";
        }
    }
}
