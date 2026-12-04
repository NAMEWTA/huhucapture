param(
    [Parameter(Mandatory)][string] $Baseline,
    [Parameter(Mandatory)][string] $Candidate,
    [Parameter(Mandatory)][string] $Output,
    [int] $Runs = 5
)
$ErrorActionPreference = 'Stop'
if ($Runs -lt 1 -or (Test-Path -LiteralPath $Output)) { throw 'Supply a positive count and a new output file' }
$executables = @{ baseline = (Get-Item -LiteralPath $Baseline).FullName; candidate = (Get-Item -LiteralPath $Candidate).FullName }
$directory = (Get-Item -LiteralPath (Split-Path -Parent $Output)).FullName

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class CaptureMonitor {
    [StructLayout(LayoutKind.Sequential)] struct Rect { public int l, t, r, b; }
    [StructLayout(LayoutKind.Sequential)] struct Info { public int size; public Rect full, work; public int flags; }
    [DllImport("user32.dll")] static extern IntPtr MonitorFromWindow(IntPtr hwnd, uint flags);
    [DllImport("user32.dll", EntryPoint="GetMonitorInfoW")] static extern bool GetMonitorInfo(IntPtr monitor, ref Info info);
    [DllImport("user32.dll")] static extern bool GetWindowRect(IntPtr hwnd, out Rect rect);
    [DllImport("user32.dll")] static extern bool IsWindowVisible(IntPtr hwnd);
    public static bool CoversMonitor(IntPtr hwnd) {
        Rect r; var info = new Info { size = Marshal.SizeOf(typeof(Info)) };
        if (!IsWindowVisible(hwnd) || !GetWindowRect(hwnd, out r) ||
            !GetMonitorInfo(MonitorFromWindow(hwnd, 0), ref info)) return false;
        return r.l <= info.full.l && r.t <= info.full.t && r.r >= info.full.r && r.b >= info.full.b;
    }
}
'@

$samples = @()
foreach ($run in 1..$Runs) {
    $order = if ($run % 2) { 'baseline','candidate' } else { 'candidate','baseline' }
    foreach ($version in $order) {
        $profile = [IO.Directory]::CreateDirectory((Join-Path $directory ([guid]::NewGuid().ToString())))
        $start = [Diagnostics.ProcessStartInfo]::new()
        $start.FileName = $executables[$version]
        $start.Arguments = '--auto-quit "--portable-dir=' + $profile.FullName + '"'
        $start.UseShellExecute = $false
        $clock = [Diagnostics.Stopwatch]::StartNew()
        $process = [Diagnostics.Process]::Start($start)
        try {
            do {
                $process.Refresh()
                if ($process.HasExited -or $clock.Elapsed.TotalSeconds -gt 15) { throw 'Capture surface did not appear' }
                if ($process.MainWindowTitle -eq 'huhucapture' -and [CaptureMonitor]::CoversMonitor($process.MainWindowHandle)) { break }
                Start-Sleep -Milliseconds 5
            } while ($true)
            $sample = [pscustomobject]@{ run = $run; version = $version; ms = $clock.Elapsed.TotalMilliseconds
                working_set = $process.WorkingSet64; peak_working_set = $process.PeakWorkingSet64
                private_bytes = $process.PrivateMemorySize64 }
            if (!$process.CloseMainWindow() -or !$process.WaitForExit(10000) -or $process.ExitCode -ne 0) {
                throw 'The one-shot capture did not cancel and exit cleanly'
            }
            $samples += $sample
            Write-Output $sample
        } finally {
            if (!$process.HasExited) { $process.Kill(); $process.WaitForExit() }
            $process.Dispose()
        }
    }
}
$samples | ConvertTo-Json | Set-Content -LiteralPath $Output -Encoding utf8
