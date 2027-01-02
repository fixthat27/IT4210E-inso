# Run from any directory. No persistent PATH changes or drive mappings.
param(
    [string]$TouchGfxRoot = 'H:\TouchGFX\4.27.0',
    [ValidateRange(1, 32)][int]$Jobs = 5,
    [switch]$ImportMaps,
    [switch]$Smoke
)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath "$PSScriptRoot\..\..").Path
if ($ImportMaps) {
    & python "$PSScriptRoot\osu_to_cpp.py"
    if ($LASTEXITCODE) { throw 'Map import failed. No firmware was built.' }
}
$mingw = "$TouchGfxRoot\env\MinGW"
$msys = "$mingw\msys\1.0"
$generator = "$TouchGfxRoot\designer\tgfx.exe"
if (!(Test-Path -LiteralPath $generator)) {
    throw 'Set -TouchGfxRoot to the TouchGFX 4.27.0 installation directory.'
}
function Invoke-InsoMake {
    & "$msys\bin\make.exe" "-j$Jobs" @args
    if ($LASTEXITCODE) { throw "make failed ($LASTEXITCODE)" }
}

$oldPath = $env:PATH
$mapped = $null
Push-Location
try {
    # Generated makefiles reject spaces. Keep CH340/InsoLink visible to the compiler.
    if ($root -match '\s') {
        $letter = 84..68 | ForEach-Object { [char]$_ } |
            Where-Object { !(Get-PSDrive -Name $_ -ErrorAction SilentlyContinue) } |
            Select-Object -First 1
        if (!$letter) { throw 'No free drive letter for the build.' }
        $drive = "$letter" + ':'
        subst.exe $drive $root
        if ($LASTEXITCODE) { throw 'Could not map repository directory.' }
        $mapped = $drive
        $root = $drive
    }
    Set-Location -LiteralPath "$root\STM32\TouchGFX"
    $env:PATH = "$msys\bin;$mingw\bin;$msys\gnu-arm-gcc\bin;$msys\Ruby4.0.6-1-x64\bin;$TouchGfxRoot\designer;$oldPath"
    & $generator generate -p osuBootleg.touchgfx
    if ($LASTEXITCODE) { throw 'TouchGFX generation failed.' }
    Invoke-InsoMake -f simulator/gcc/Makefile assets
    Invoke-InsoMake -f ../gcc/Makefile
    Invoke-InsoMake -f simulator/gcc/Makefile
    if ($Smoke) {
        Invoke-InsoMake -f generated/simulator/gcc/Makefile build_executable object_output_path=build/smoke/obj simulator_executable=smoke.exe user_cflags=-DRHYTHM_SMOKE ADDITIONAL_SOURCES=../tests/simulator_smoke.cpp
        Set-Location build/bin
        $oldDrivers = @($env:SDL_VIDEODRIVER, $env:SDL_RENDER_DRIVER, $env:SDL_AUDIODRIVER)
        try {
            $env:SDL_VIDEODRIVER = 'dummy'
            $env:SDL_RENDER_DRIVER = 'software'
            $env:SDL_AUDIODRIVER = 'dummy'
            $test = Start-Process -FilePath "$PWD\smoke.exe" -WorkingDirectory $PWD -WindowStyle Hidden -Wait -PassThru
            if ($test.ExitCode -ne 0 -or (Get-Content smoke.log -Tail 1) -ne 'PASS') {
                throw 'Smoke test failed. Check TouchGFX/build/bin/smoke.log.'
            }
            Write-Output 'TouchGFX smoke test passed.'
        } finally {
            $env:SDL_VIDEODRIVER, $env:SDL_RENDER_DRIVER, $env:SDL_AUDIODRIVER = $oldDrivers
        }
    }
} finally {
    Pop-Location
    $env:PATH = $oldPath
    if ($mapped) { subst.exe $mapped /D }
}
