// midiin_test.cs - WinMM MIDI input listener (independent of browser)
// build: Add-Type -Path .\midiin_test.cs -ReferencedAssemblies ... (uses csc via Add-Type)
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public class MidiInTest
{
    const int CALLBACK_FUNCTION = 0x00030000;
    const int MMSYSERR_NOERROR = 0;

    [StructLayout(LayoutKind.Sequential, CharSet = CharSet.Unicode)]
    public struct MIDIINCAPS
    {
        public ushort wMid;
        public ushort wPid;
        public uint vDriverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst = 32)] public string szPname;
    }

    [DllImport("winmm.dll", CharSet = CharSet.Unicode)]
    static extern int midiInGetNumDevs();
    [DllImport("winmm.dll", CharSet = CharSet.Unicode)]
    static extern int midiInGetDevCaps(IntPtr uDeviceID, ref MIDIINCAPS caps, int cbMidiInCaps);
    [DllImport("winmm.dll")]
    static extern int midiInOpen(out IntPtr lphMidiIn, int uDeviceID, MidiInProc dwCallback, IntPtr dwInstance, int dwFlags);
    [DllImport("winmm.dll")]
    static extern int midiInStart(IntPtr hMidiIn);
    [DllImport("winmm.dll")]
    static extern int midiInStop(IntPtr hMidiIn);
    [DllImport("winmm.dll")]
    static extern int midiInClose(IntPtr hMidiIn);
    [DllImport("winmm.dll")]
    static extern int midiInReset(IntPtr hMidiIn);

    delegate void MidiInProc(IntPtr hMidiIn, int wMsg, IntPtr dwInstance, IntPtr dwParam1, IntPtr dwParam2);

    // keep delegate alive
    static MidiInProc _proc;
    static readonly List<string> _msgs = new List<string>();
    static readonly object _lock = new object();

    static void OnMidi(IntPtr h, int msg, IntPtr inst, IntPtr p1, IntPtr p2)
    {
        if (msg == 0x3C3) // MIM_DATA
        {
            int d = (int)p1;
            lock (_lock) _msgs.Add(string.Format("{0:X2} {1:X2} {2:X2}", d & 0xFF, (d >> 8) & 0xFF, (d >> 16) & 0xFF));
        }
    }

    public static void Main(string[] args)
    {
        int seconds = args.Length > 0 ? int.Parse(args[0]) : 6;
        int n = midiInGetNumDevs();
        Console.WriteLine("midiIn devices = " + n);
        int target = -1;
        for (int i = 0; i < n; i++)
        {
            MIDIINCAPS caps = new MIDIINCAPS();
            midiInGetDevCaps((IntPtr)i, ref caps, Marshal.SizeOf(typeof(MIDIINCAPS)));
            Console.WriteLine("  [" + i + "] " + caps.szPname);
            if (caps.szPname != null && caps.szPname.IndexOf("13key", StringComparison.OrdinalIgnoreCase) >= 0) target = i;
        }
        if (target < 0) { Console.WriteLine("name match failed, falling back to device 0"); target = 0; }

        _proc = new MidiInProc(OnMidi);
        IntPtr h;
        int rc = midiInOpen(out h, target, _proc, IntPtr.Zero, CALLBACK_FUNCTION);
        Console.WriteLine("midiInOpen rc=" + rc);
        if (rc != MMSYSERR_NOERROR) return;
        rc = midiInStart(h);
        Console.WriteLine("midiInStart rc=" + rc);

        System.Threading.Thread.Sleep(seconds * 1000);

        midiInStop(h);
        midiInReset(h);
        midiInClose(h);
        lock (_lock)
        {
            Console.WriteLine("messages = " + _msgs.Count);
            System.IO.File.WriteAllLines("midiin_cap.txt", _msgs);
            int show = Math.Min(_msgs.Count, 12);
            for (int i = 0; i < show; i++) Console.WriteLine("  " + _msgs[i]);
        }
    }
}
