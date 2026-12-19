param(
    [Parameter(Mandatory=$true)][ValidateSet('baseline','patched')][string]$Mode
)
$ErrorActionPreference='Stop'
$prefix=$env:WFS_QT_PREFIX
$log=Join-Path $pwd "evidence/$Mode"
New-Item -ItemType Directory -Force $log | Out-Null
$env:PATH="$(Join-Path $prefix 'bin')$([IO.Path]::PathSeparator)$env:PATH"
$env:LD_LIBRARY_PATH=Join-Path $prefix 'lib'
$env:QT_PLUGIN_PATH=Join-Path $prefix 'plugins'
$env:QT_QPA_PLATFORM= 'offscreen'
$env:QT_MEDIA_BACKEND= 'ffmpeg'
Remove-Item Env:QT_NO_CPU_FEATURE,Env:WFS_BOKEH_DIAG_MASK_AVX2,Env:QT_QPA_PLATFORM_PLUGIN_PATH -ErrorAction SilentlyContinue
$gui=if($IsWindows){Join-Path $prefix 'bin/Qt6Gui.dll'}else{Join-Path $prefix 'lib/libQt6Gui.so.6.8.3'}
(Get-FileHash $gui -Algorithm SHA256).Hash | Set-Content "$log/qt-gui-sha.txt"
if($Mode -eq 'patched'){
    if((Get-Content "$log/qt-gui-sha.txt") -eq (Get-Content 'evidence/baseline/qt-gui-sha.txt')){throw 'QtGui unchanged'}
}
$exeSuffix=if($IsWindows){'.exe'}else{''}
$ffmpeg=(Get-Command ffmpeg -ErrorAction Stop).Source
$ffprobe=(Get-Command ffprobe -ErrorAction Stop).Source
# Keep stdout and stderr, and fail on the original exact tests/worker gates.
$diagMode=if($Mode -eq 'baseline'){'baseline'}else{'patched'}
python tests/rasterb6/run_b6.py --build build-raster --logs "$log/raster" --mode $diagMode 2>&1 | Tee-Object "$log/raster.txt"
if($LASTEXITCODE -ne 0){throw "Raster gate failed: $Mode"}
ctest --test-dir build-final -C Release --output-on-failure --no-tests=error -V 2>&1 | Tee-Object "$log/worker.txt"
if($LASTEXITCODE -ne 0){throw "Actual worker failed: $Mode"}
& "./build-b6b/export_benchmark$exeSuffix" $ffmpeg $ffprobe $prefix 2>&1 | Tee-Object "$log/benchmark.txt"
if($LASTEXITCODE -ne 0){throw "1080p benchmark failed: $Mode"}
& "./build-b6b/media_probe$exeSuffix" (Join-Path $pwd 'media-fixture.mp4') $prefix 2>&1 | Tee-Object "$log/media.txt"
if($LASTEXITCODE -ne 0){throw "SDK media probe failed: $Mode"}
if($Mode -eq 'patched'){
    ctest --test-dir build-project -C Release -N 2>&1 | Tee-Object "$log/project-list.txt"
    if($LASTEXITCODE -ne 0 -or -not (Select-String -Path "$log/project-list.txt" -Pattern 'Total Tests: 43')){throw 'Expected 43 project tests'}
    ctest --test-dir build-project -C Release --output-on-failure --timeout 180 --no-tests=error -V 2>&1 | Tee-Object "$log/project.txt"
    if($LASTEXITCODE -ne 0){throw 'Patched project regression failed'}
}
if($IsWindows){
    $deploy=Join-Path $pwd "deploy-$Mode"
    cmake --install build-app --config Release --prefix $deploy 2>&1 | Tee-Object "$log/deploy-install.txt"
    if($LASTEXITCODE -ne 0){throw 'Deployment install failed'}
    $apps=@(Get-ChildItem $deploy -Recurse -File -Filter WaveformStudio.exe)
    if($apps.Count -ne 1){throw 'Expected single installed application'}
    $app=$apps[0];$bin=$app.Directory.FullName
    $platforms=Join-Path $bin 'platforms'
    if(-not (Test-Path (Join-Path $platforms 'qwindows.dll'))){throw 'Missing Windows platform plugin'}
    # Offscreen plugin is a CI-only addition to exercise the deployed runtime
    # on a headless runner. Never substitute SDK DLLs or FFmpeg dependencies.
    if(-not (Test-Path (Join-Path $platforms 'qoffscreen.dll'))){
        Copy-Item (Join-Path $prefix 'plugins/platforms/qoffscreen.dll') $platforms
    }
    $deployedGui=Join-Path $bin 'Qt6Gui.dll'
    if((Get-FileHash $deployedGui).Hash -ne (Get-Content "$log/qt-gui-sha.txt")){throw 'Wrong deployed QtGui'}
    Copy-Item "./build-b6b/media_probe.exe" $bin
    Get-ChildItem $deploy -Recurse -File | ForEach-Object{
        "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash) $($_.FullName.Substring($deploy.Length))"
    } | Set-Content "$log/deployment-hashes.txt"
    $oldPath=$env:PATH
    $env:PATH="$env:SystemRoot\System32;$env:SystemRoot"
    Remove-Item Env:QT_PLUGIN_PATH,Env:QT_QPA_PLATFORM_PLUGIN_PATH,Env:QTDIR,Env:QT_ROOT_DIR,Env:LD_LIBRARY_PATH -ErrorAction SilentlyContinue
    & (Join-Path $bin 'media_probe.exe') (Join-Path $pwd 'media-fixture.mp4') $deploy 2>&1 | Tee-Object "$log/deployed-media.txt"
    if($LASTEXITCODE -ne 0){throw 'Clean deployed media probe failed'}
    $process=Start-Process -FilePath $app.FullName -WorkingDirectory $bin -PassThru
    try{
        Start-Sleep -Seconds 5
        $process.Refresh()
        if($process.HasExited){throw "Deployed application exited early: $($process.ExitCode)"}
        $loaded=@($process.Modules | Where-Object {$_.ModuleName -like 'Qt6*.dll'})
        if($loaded.Count -lt 3){throw 'Unable to establish deployed Qt module identity'}
        foreach($module in $loaded){
            if(-not $module.FileName.StartsWith($deploy+[IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)){
                throw "Unexpected loaded Qt DLL: $($module.FileName)"
            }
        }
        $loaded | ForEach-Object {$_.FileName} | Set-Content "$log/deployed-app-modules.txt"
        'WFS-B6B installed app survived offscreen startup; terminated by harness' | Set-Content "$log/deployed-app.txt"
    }finally{
        if(-not $process.HasExited){Stop-Process -Id $process.Id -Force}
        $env:PATH=$oldPath
    }
    Remove-Item $deploy -Recurse -Force
}
