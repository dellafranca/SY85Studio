# Optional developer-only test. Does not run from Studio or open any port until
# the developer explicitly supplies -DeviceId. No MIDI output, no SysEx.
[CmdletBinding()]
param([int]$DeviceId=-1,[ValidateRange(2,20)][int]$Seconds=8)
$ErrorActionPreference='Stop'
if([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT){throw 'Windows only'}
if(!('SY85ControllerProbe' -as [type])){
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Threading;

public static class SY85ControllerProbe {
    [StructLayout(LayoutKind.Sequential, CharSet=CharSet.Unicode)]
    public struct Caps {
        public ushort manufacturer, product;
        public uint driverVersion;
        [MarshalAs(UnmanagedType.ByValTStr, SizeConst=32)] public string name;
        public uint support;
    }
    [UnmanagedFunctionPointer(CallingConvention.Winapi)]
    private delegate void InputCallback(IntPtr handle,uint msg,UIntPtr instance,UIntPtr param1,UIntPtr param2);
    [DllImport("winmm.dll")] public static extern uint midiInGetNumDevs();
    [DllImport("winmm.dll", CharSet=CharSet.Unicode, ExactSpelling=true)]
    private static extern uint midiInGetDevCapsW(UIntPtr id,out Caps caps,uint size);
    [DllImport("winmm.dll")] private static extern uint midiInOpen(out IntPtr handle,uint id,InputCallback cb,UIntPtr instance,uint flags);
    [DllImport("winmm.dll")] private static extern uint midiInStart(IntPtr handle);
    [DllImport("winmm.dll")] private static extern uint midiInStop(IntPtr handle);
    [DllImport("winmm.dll")] private static extern uint midiInReset(IntPtr handle);
    [DllImport("winmm.dll")] private static extern uint midiInClose(IntPtr handle);
    private static int onCount,offCount;
    // Keep the delegate rooted for the entire P/Invoke lifetime. No WinMM
    // calls, allocation, display or forwarding in the driver callback.
    private static readonly InputCallback callback=Observe;
    private static void Observe(IntPtr handle,uint msg,UIntPtr instance,UIntPtr param1,UIntPtr param2){
        if(msg!=0x3c3 && msg!=0x3cc)return; // MIM_DATA / MIM_MOREDATA
        uint data=unchecked((uint)param1.ToUInt64());
        uint type=data & 0xf0, velocity=(data>>16)&0x7f;
        if(type==0x90 && velocity!=0)Interlocked.Increment(ref onCount);
        else if(type==0x80 || (type==0x90 && velocity==0))Interlocked.Increment(ref offCount);
    }
    public static string Name(uint id){
        Caps caps;
        uint rc=midiInGetDevCapsW(new UIntPtr(id),out caps,(uint)Marshal.SizeOf(typeof(Caps)));
        if(rc!=0)throw new InvalidOperationException("Cannot read device name. WinMM result "+rc);
        return caps.name;
    }
    public static string Probe(uint id,int seconds){
        onCount=offCount=0;
        IntPtr h;
        uint rc=midiInOpen(out h,id,callback,UIntPtr.Zero,0x30000);
        if(rc!=0)return "OPEN FAILED. WinMM result "+rc+" (4 commonly means allocated by another client). No note capture attempted.";
        string result;
        try{
            rc=midiInStart(h);
            if(rc!=0)result="START FAILED. WinMM result "+rc;
            else {
                Console.WriteLine("Play the selected physical controller now; check that Ableton still sounds normally.");
                Thread.Sleep(seconds*1000);
                result="NOTE ON: "+Interlocked.CompareExchange(ref onCount,0,0)+" | NOTE OFF: "+Interlocked.CompareExchange(ref offCount,0,0);
            }
        }finally{
            uint stop=midiInStop(h),reset=midiInReset(h),close=midiInClose(h);
            Console.WriteLine("Port cleanup status (zero is success): stop="+stop+" reset="+reset+" close="+close);
        }
        GC.KeepAlive(callback);
        return result;
    }
}
'@
}
$deviceCount=[int][SY85ControllerProbe]::midiInGetNumDevs()
if($DeviceId -lt 0){
    Write-Host 'Read-only device list; no MIDI ports opened.'
    for($i=0;$i -lt $deviceCount;$i++){
        try{Write-Host "$i : $([SY85ControllerProbe]::Name([uint32]$i))"}catch{Write-Warning $_}
    }
    Write-Host 'If desired, rerun with -DeviceId <controller ID> while Ableton is using that controller. Never select the SY85 interface.'
    exit 0
}
if($DeviceId -ge $deviceCount){throw 'Invalid device ID; run without arguments to enumerate ports'}
$name=[SY85ControllerProbe]::Name([uint32]$DeviceId)
# This experiment uses only the A61. Reject hardware interface names, generic
# ports, DAW-control ports and wrong devices; no guessing or opening all ports.
if($name -notmatch '(?i)komplete.*a61' -or $name -match '(?i)DAW|UMC|SY85'){
    throw "Refusing '$name'; select only the physical Komplete Kontrol A61 MIDI input, not the DAW/control port or SY85 interface."
}
Write-Host "Testing $name for $Seconds seconds. This opens only a read-only WinMM input in this console process."
Write-Host 'Save the Set before testing; close this console if a driver hangs. No output is ever opened.'
Write-Host ([SY85ControllerProbe]::Probe([uint32]$DeviceId,$Seconds))
