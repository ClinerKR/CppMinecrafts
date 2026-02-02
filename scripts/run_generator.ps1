<#
PowerShell 스크립트: 압축을 풀어 `classes/` 폴더에 넣은 .class 파일들을 자동으로 제너레이터에 입력하여
C++ 소스(`generated/`)를 생성합니다.

사용법(워크스페이스 루트에서 실행 권장):
  1) PowerShell을 열고 프로젝트 루트로 이동
     cd "C:\Users\Administrator\source\repos\CppMinecraft"
  2) 스크립트 실행
     .\scripts\run_generator.ps1 -ClassesDir .\classes -OutDir .\generated -Configuration Debug

파라미터:
  -ClassesDir   : .class 파일들이 들어있는 폴더(기본: .\classes)
  -OutDir       : 생성될 C++ 파일 출력 폴더(기본: .\generated)
  -Configuration: 빌드 구성(기본: Debug)

이 스크립트는:
  1) 지정된 ClassesDir가 존재하는지 확인
  2) `generator.exe` 를 워크스페이스에서 검색; 없으면 msbuild로 빌드 시도
  3) `generator.exe` 를 실행하여 OutDir에 생성

주의: 로컬 환경에서 실행하세요. 원격으로 파일에 접근할 수 없습니다.
#>
param(
    [string]$ClassesDir = ".\classes",
    [string]$OutDir = ".\generated",
    [string]$Configuration = "Debug",
    [string]$Version = "1.21.11",
    [string]$GeneratorExe = ""
)

Write-Host "[run_generator] 시작: ClassesDir='$ClassesDir' OutDir='$OutDir' Configuration='$Configuration'"

# 절대 경로로 정규화
$workspace = (Get-Location).Path
$classesPath = Resolve-Path -LiteralPath $ClassesDir -ErrorAction SilentlyContinue
if (-not $classesPath) {
    Write-Host "지정된 ClassesDir을 찾을 수 없음: $ClassesDir -> 자동 탐색 시도"
    # 워크스페이스 루트에 Version 이름의 폴더가 있는지 확인
    $verDir = Get-ChildItem -Path $workspace -Directory -Recurse -ErrorAction SilentlyContinue | Where-Object { $_.Name -like "*$Version*" } | Select-Object -First 1
    if ($verDir) {
        Write-Host "버전 폴더 발견: $($verDir.FullName) -> 사용합니다."
        $classesPath = $verDir.FullName
    } else {
        # .class 파일을 포함하는 최상위 폴더 자동 탐색
        $firstClass = Get-ChildItem -Path $workspace -Recurse -Filter "*.class" -File -ErrorAction SilentlyContinue | Select-Object -First 1
        if ($firstClass) {
            $rel = $firstClass.FullName.Substring($workspace.Length).TrimStart('\')
            $firstComp = $rel.Split('\')[0]
            $detected = Join-Path $workspace $firstComp
            Write-Host ".class 파일이 발견되었습니다: $($firstClass.FullName) -> 상위 루트로 추정: $detected"
            $classesPath = $detected
        }
    }
}
if (-not $classesPath) {
    Write-Error "Classes 폴더를 찾을 수 없습니다: $ClassesDir\n-> 압축을 풀어 .class 파일들이 이 폴더에 위치하도록 하세요."
    exit 1
}
$classesPath = Resolve-Path -LiteralPath $classesPath -ErrorAction Stop
$classesPath = $classesPath.Path
$outPath = Join-Path $workspace $OutDir
if (-not (Test-Path $outPath)) { New-Item -ItemType Directory -Path $outPath | Out-Null }

# generator.exe 검색
function Find-GeneratorExe {
    param($root)
    # 우선 generator.exe 검색
    $found = Get-ChildItem -Path $root -Recurse -Filter generator.exe -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($found) { return $found }

    # generator 명칭 포함 exe 검색
    $found = Get-ChildItem -Path $root -Recurse -Include "*generator*.exe" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($found) { return $found }

    # 프로젝트명 기반 exe 검색(예: CppMinecraft.exe)
    $projExe = Get-ChildItem -Path $root -Recurse -Include "*.exe" -File -ErrorAction SilentlyContinue | Where-Object { $_.FullName -match "\\\\Debug\\\\|\\\\Release\\\\|\\\\bin\\\\" } | Select-Object -First 1
    if ($projExe) { return $projExe }

    # 마지막으로 워크스페이스 루트 아래의 첫 번째 exe
    $any = Get-ChildItem -Path $root -Recurse -Filter "*.exe" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    return $any
}

# 우선 사용자가 명시한 GeneratorExe가 있으면 사용
if ($GeneratorExe -and (Test-Path $GeneratorExe)) {
    $generator = Get-Item -Path $GeneratorExe
} else {
    $generator = Find-GeneratorExe -root $workspace
}

if (-not $generator) {
    Write-Host "실행 파일을 찾을 수 없습니다. 솔루션을 빌드합니다 (msbuild 필요)."
    $sln = Get-ChildItem -Path $workspace -Filter "*.sln" -File | Select-Object -First 1
    if (-not $sln) { Write-Error "솔루션 파일(.sln)을 찾을 수 없습니다. Visual Studio 솔루션이 워크스페이스에 있어야 합니다."; exit 1 }
    Write-Host "솔루션 파일: $($sln.FullName) -> 빌드 시작"

    $msbuild = Get-Command msbuild -ErrorAction SilentlyContinue
    if (-not $msbuild) { Write-Error "msbuild를 찾을 수 없습니다. Visual Studio 또는 Build Tools가 필요합니다."; exit 1 }

    Write-Host "msbuild $($sln.FullName) /p:Configuration=$Configuration"
    $res = & msbuild $sln.FullName /p:Configuration=$Configuration
    if ($LASTEXITCODE -ne 0) { Write-Error "빌드 실패: msbuild 종료코드 $LASTEXITCODE"; exit 1 }

    # 다시 검색
    $generator = Find-GeneratorExe -root $workspace
    if (-not $generator) { Write-Error "빌드 후에도 실행 파일을 찾을 수 없습니다."; exit 1 }
}

Write-Host "실행 파일 발견: $($generator.FullName)"

# generator 실행
$genPath = $generator.FullName
$cmd = "`"$genPath`" `"$classesPath`" `"$outPath`""
Write-Host "실행: $cmd"

$proc = Start-Process -FilePath $genPath -ArgumentList "`"$classesPath`"", "`"$outPath`"" -NoNewWindow -Wait -PassThru
if ($proc.ExitCode -ne 0) {
    Write-Error "generator.exe 실행 실패 (ExitCode=$($proc.ExitCode))"
    exit $proc.ExitCode
}

Write-Host "완료: 생성된 파일은 $outPath 에 저장되었습니다."
