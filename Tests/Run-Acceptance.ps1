[CmdletBinding()]
param([ValidateSet('Debug','Release','Both')][string]$Configuration='Release')

$ErrorActionPreference='Stop'
$root=Split-Path $PSScriptRoot -Parent
$runId=(Get-Date -Format 'yyyyMMdd-HHmmss-fff')+'-'+[guid]::NewGuid().ToString('N').Substring(0,8)
$out=Join-Path $root "TestResults\$runId"
$null=New-Item $out -ItemType Directory -Force
$rows=New-Object 'System.Collections.Generic.List[object]'
$oldReport=$env:HYDRASIM_CHECK_REPORT
function Add-Result($group,$name,$status,$expected,$actual,$actions,$ms) {
    $rows.Add([pscustomobject]@{ configuration=$config; group=[string]$group; name=[string]$name; status=[string]$status; expected=[string]$expected; actual=[string]$actual; actions=[string]$actions; ms=$ms })
}
function Encode($value) { [Net.WebUtility]::HtmlEncode([string]$value) }
function Write-Reports {
    $path=Join-Path $out 'results.json'
    $payload=[ordered]@{run=$runId;computer=$env:COMPUTERNAME;os=[Environment]::OSVersion.VersionString;configuration=$Configuration;tests=$rows.ToArray()}
    $payload|ConvertTo-Json -Depth 6|Set-Content -LiteralPath $path -Encoding UTF8
    $html=New-Object Text.StringBuilder
    $null=$html.Append('<!doctype html><meta charset="utf-8"><title>HydraSIM acceptance</title><style>body{max-width:1100px;margin:3rem auto;padding:0 2rem;font:16px/1.5 system-ui;color:#233746}h1{color:#295c79}details{border-top:1px solid #c1ccd3;padding:8px}summary{cursor:pointer}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#f4f7f8;padding:.7rem}.PASS{color:#216a40}.FAIL,.BLOCKED{color:#a5362b}small{color:#526778}</style><h1>HydraSIM acceptance</h1>')
    $null=$html.Append('<p>'+ (Encode $runId)+' &middot; '+(Encode $env:COMPUTERNAME)+' &middot; '+(Encode $Configuration)+'</p>')
    foreach ($g in ($rows | Group-Object status)) { $null=$html.Append('<b class="'+(Encode $g.Name)+'">'+(Encode $g.Count)+' '+(Encode $g.Name)+'</b> &nbsp; ') }
    $caseFolder=Join-Path $out 'cases'
    $null=New-Item $caseFolder -ItemType Directory -Force
    $index=0
    foreach ($g in ($rows | Group-Object configuration,group)) {
        $index++
        $caseName=('case-{0:d3}.html' -f $index)
        $caseStart=$html.Length
        $null=$html.Append('<h2>'+(Encode $g.Name)+'</h2><p><a href="cases/'+$caseName+'">Open individual case report</a></p>')
        foreach ($r in $g.Group) {
            $null=$html.Append('<details><summary><b class="'+(Encode $r.status)+'">'+(Encode $r.status)+'</b> '+(Encode $r.name)+'</summary><p>'+(Encode $r.actions)+'</p><strong>Expected</strong><pre>'+(Encode $r.expected)+'</pre><strong>Observed</strong><pre>'+(Encode $r.actual)+'</pre>')
            if($null -ne $r.ms){$null=$html.Append('<small>'+(Encode $r.ms)+' ms</small>')}
            $null=$html.Append('</details>')
        }
        $part=$html.ToString($caseStart,$html.Length-$caseStart)
        $part=$part.Replace('href="cases/'+$caseName+'"','href="../report.html"').Replace('Open individual case report','All test cases').Replace('<details>','<details open>')
        ('<!doctype html><meta charset="utf-8"><title>HydraSIM test case</title><style>body{max-width:980px;margin:3rem auto;padding:0 2rem;font:16px/1.5 system-ui;color:#233746}pre{white-space:pre-wrap;overflow-wrap:anywhere;background:#f3f6f7;padding:.7rem}.FAIL{color:#a5362b}.PASS{color:#22683f}details{border-top:1px solid #bdc9ce;padding:.6rem}</style><small>'+(Encode $runId)+'</small>'+$part)|Set-Content -LiteralPath (Join-Path $caseFolder $caseName) -Encoding UTF8
    }
    $html.ToString()|Set-Content -LiteralPath (Join-Path $out 'report.html') -Encoding UTF8
}
$configs=@($Configuration)
if($Configuration -eq 'Both'){$configs=@('Debug','Release')}
try {
    foreach($config in $configs){
        $caseDir=Join-Path $out $config
        $fixture=Join-Path $caseDir 'fixture'
        $null=New-Item $fixture -ItemType Directory -Force
        $buildLog=Join-Path $caseDir 'build.log'
        $nativeReport=Join-Path $caseDir 'native-checks.tsv'
        $env:HYDRASIM_CHECK_REPORT=$nativeReport
        $clock=[Diagnostics.Stopwatch]::StartNew()
        Write-Host "Building $config and running native deployment tests..."
        # Keep the distribution's normal build and smoke-test entry point.
        & (Join-Path $root 'build.cmd') $config 2>&1 | Out-File -LiteralPath $buildLog -Encoding utf8
        $nativeExit=$LASTEXITCODE
        $built=$nativeExit -eq 0
        Add-Result 'Build and native deployment' 'Build all three applications and execute native smoke tests' $(if($built){'PASS'}else{'FAIL'}) 'Exit code 0' ("Exit "+$LASTEXITCODE+". See "+$config+"/build.log") "build.cmd $config" $clock.ElapsedMilliseconds
        if(Test-Path $nativeReport){
            foreach($test in (Import-Csv $nativeReport -Delimiter "`t")){
                $ok=[int]$test.Failed -eq 0
                Add-Result ('Native / '+$test.Group) $test.Check $(if($ok){'PASS'}else{'FAIL'}) 'All recorded assertions satisfied' ("Passed samples "+$test.Passed+", failed samples "+$test.Failed) ($test.File+' line '+$test.Line) $null
            }
        } elseif($built) {
            Add-Result 'Reporting' 'Native assertion evidence' 'FAIL' 'Per-assertion report exists' 'No native-checks.tsv produced' 'Read core test report' $null
        }
        Write-Reports
        if(!$built -and $nativeExit -ne 2){Add-Result 'Desktop' 'Run GUI scenarios' 'BLOCKED' 'Successful native build and smoke test' 'Build or smoke test failed' 'See build.log' $null;continue}
        Remove-Item Env:HYDRASIM_CHECK_REPORT -ErrorAction SilentlyContinue
        foreach($dir in @('Shared','Libraries','Examples')){Copy-Item -LiteralPath (Join-Path $root $dir) -Destination $fixture -Recurse}
        foreach($app in @('HydraPLANT','HydraDEV','HydraTrace')){Copy-Item -LiteralPath (Join-Path $root "bin\x64\$config\$app.exe") -Destination $fixture}
        Set-Content -LiteralPath (Join-Path $fixture '.acceptance-fixture') $runId
        $desktopIds=@('PIN-001','PLANT-001','VIEW-001','DEPLOY-001','RUNTIME-001','TEMPLATE-001','DEV-001','EDITOR-001','ENUM-001','TRACE-001','RUNNER-001','PIN-RUNTIME-001')
        @('HydraSIM-v1 0')+$desktopIds | Set-Content -LiteralPath (Join-Path $caseDir 'selection.txt') -Encoding Ascii
        Write-Host "Operating all three $config applications in a disposable project..."
        $driver=Start-Process -FilePath (Join-Path $fixture 'HydraPLANT.exe') -ArgumentList '--desktop' -WorkingDirectory $fixture -PassThru -NoNewWindow -RedirectStandardOutput (Join-Path $caseDir 'driver.out') -RedirectStandardError (Join-Path $caseDir 'driver.err')
        $finished=$driver.WaitForExit(1800000)
        if(!$finished){$driver.Kill();$driver.WaitForExit()}
        $driver.Refresh()
        $events=Join-Path $caseDir 'desktop.jsonl'
        if(Test-Path $events){foreach($line in (Get-Content -LiteralPath $events -Encoding UTF8)){if($line){$event=$line|ConvertFrom-Json;Add-Result ($event.app+' / '+$event.group) $event.name $event.status $event.expected $event.actual $event.actions $event.ms}}}
        $matrixPath=Join-Path $caseDir 'case-matrix.tsv'
        $matrix=@()
        if(Test-Path $matrixPath){$matrix=@(Import-Csv $matrixPath -Delimiter "`t")}
        $eligible=@($matrix | Where-Object { $_.Selected -eq '1' -and $_.Status -eq 'PASS' -and [int]$_.Observations -gt 0 } | ForEach-Object {$_.ID} | Sort-Object -Unique)
        $ok=$finished -and $driver.ExitCode -eq 0 -and (Test-Path $events) -and $eligible.Count -eq $desktopIds.Count -and @($desktopIds|Where-Object {$_ -notin $eligible}).Count -eq 0
        Add-Result 'Desktop' 'Scenario runner completed' $(if($ok){'PASS'}else{'FAIL'}) 'All scenarios and button inventory pass' ("Exit "+$driver.ExitCode+", within time budget "+$finished) 'Run HydraPLANT --desktop' $null
        # The retained fixture includes saved drafts, traces and per-build compiler logs.
        Write-Reports
    }
} catch {
    Add-Result 'Runner' 'Complete acceptance run' 'FAIL' 'All requested phases executed' $_.Exception.ToString() 'Acceptance orchestration' $null
} finally {
    $env:HYDRASIM_CHECK_REPORT=$oldReport
    Write-Reports
    Write-Host ("Report: "+(Join-Path $out 'report.html'))
}
if(@($rows|Where-Object {$_.status -ne 'PASS'}).Count){exit 1}
exit 0
