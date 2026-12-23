# Visual-only loopback test; does not transmit MIDI or access A61/UMC404HD.
# Enable Ableton MIDI monitor (UDP), connect the bridge and open Performance.
$ErrorActionPreference = 'Stop'
$packet = New-Object byte[] 100
[Text.Encoding]::ASCII.GetBytes('/sy85/keys').CopyTo($packet,0)
[Text.Encoding]::ASCII.GetBytes(',' + ('i' * 17)).CopyTo($packet,12)
# C3 = MIDI 60. Bitmap byte 7, bit 4. Event = 0x000001BC.
$packet[63] = 16
$packet[98] = 1
$packet[99] = 188
$udp = New-Object Net.Sockets.UdpClient
try {
    1..40 | ForEach-Object {
        [void]$udp.Send($packet,$packet.Length,'127.0.0.1',45887)
        Start-Sleep -Milliseconds 50
    }
    $packet[63] = 0
    1..4 | ForEach-Object {
        [void]$udp.Send($packet,$packet.Length,'127.0.0.1',45887)
        Start-Sleep -Milliseconds 50
    }
} finally { $udp.Dispose() }
Write-Host 'Visual-only C3 hold and release sent. No hardware MIDI was sent.'
