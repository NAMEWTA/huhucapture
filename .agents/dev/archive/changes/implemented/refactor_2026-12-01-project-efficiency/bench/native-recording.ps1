param(
    [Parameter(Mandatory)][string]$Baseline,
    [Parameter(Mandatory)][string]$Candidate,
    [Parameter(Mandatory)][string]$Evidence,
    [string]$Size = '256x192',
    [switch]$StaticPattern,
    [ValidateRange(1, 10)][int]$Pairs = 1
)

$ErrorActionPreference = 'Stop'
if ($Size -notmatch '^[0-9]+x[0-9]+$') { throw 'Specify logical dimensions as widthxheight' }
$baseExe = (Resolve-Path -LiteralPath $Baseline).Path
$newExe = (Resolve-Path -LiteralPath $Candidate).Path
$root = (New-Item -Type Directory -Path $Evidence).FullName
$record = [System.Collections.Generic.List[object]]::new()
for ($pair = 0; $pair -lt $Pairs; ++$pair) {
    $order = if ($pair % 2 -eq 0) { @('baseline', 'candidate') } else { @('candidate', 'baseline') }
    foreach ($label in $order) {
        $exe = if ($label -eq 'baseline') { $baseExe } else { $newExe }
        $folder = (New-Item -Type Directory -Path (Join-Path $root "$pair-$label")).FullName
        $info = [System.Diagnostics.ProcessStartInfo]::new()
        $info.FileName = $exe
        $suffix = if ($StaticPattern) { ' static' } else { '' }
        $info.Arguments = '"' + $folder + '" --sustained ' + $Size + $suffix
        $info.UseShellExecute = $false
        $info.CreateNoWindow = $true
        $info.RedirectStandardOutput = $true
        $info.RedirectStandardError = $true
        $info.EnvironmentVariables['QT_QPA_PLATFORM'] = 'windows'
        $watch = [System.Diagnostics.Stopwatch]::StartNew()
        $process = [System.Diagnostics.Process]::Start($info)
        $stdout = $process.StandardOutput.ReadToEndAsync()
        $stderr = $process.StandardError.ReadToEndAsync()
        $samples = [System.Collections.Generic.List[object]]::new()
        while (!$process.WaitForExit(250)) {
            try {
                $process.Refresh()
                $samples.Add([pscustomobject]@{
                    ms = $watch.ElapsedMilliseconds
                    workingSet = $process.WorkingSet64
                    privateCommit = $process.PrivateMemorySize64
                })
            } catch [System.InvalidOperationException] {
                if (!$process.HasExited) { throw }
            }
        }
        Set-Content -LiteralPath (Join-Path $folder 'stdout.log') -Value $stdout.Result -Encoding UTF8
        Set-Content -LiteralPath (Join-Path $folder 'stderr.log') -Value $stderr.Result -Encoding UTF8
        $record.Add([pscustomobject]@{
            label = $label
            requestedSize = $Size
            moving = !$StaticPattern
            exitCode = $process.ExitCode
            executableSha256 = (Get-FileHash -LiteralPath $exe).Hash
            evidence = $folder
            resources = $samples.ToArray()
        })
        $process.Dispose()
        $record.ToArray() | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $root 'samples.json') -Encoding UTF8
    }
}
if ($record | Where-Object exitCode -ne 0) { exit 1 }
