<#
PowerShell 스크립트: Minecraft 버전 폴더에서 .jar를 찾아 classes/로 압축 해제합니다.
사용법:
  1) PowerShell을 열고 이 스크립트가 있는 워크스페이스 루트로 이동
  2) 실행: .\scripts\extract_minecraft_classes.ps1 -Version 1.21.11 -Workspace .

주의: 이 스크립트는 로컬 머신의 %APPDATA% 경로에 접근합니다. 원격 접근은 불가능하므로 직접 실행해야 합니다.
#>
param(
    [string]$Version = "1.21.11",
    [string]$Workspace = ".",
    [string]$JarPath = ""
)

# %APPDATA% 경로 확인
$appdata = $env:APPDATA
if (-not $appdata) {
    Write-Error "APPDATA 환경 변수가 설정되어 있지 않습니다."
    exit 1
}

# Minecraft 버전 폴더 경로 구성(있으면 사용, 없으면 경고만)
$versionPath = Join-Path $appdata (".minecraft\versions\{0}\{0}" -f $Version)
$versionPathExists = Test-Path $versionPath
if (-not $versionPathExists) {
    Write-Host "경고: 지정한 버전 폴더를 찾을 수 없습니다(무시 가능): $versionPath"
}

# .jar 파일 검색 우선순위:
# 1) 사용자가 -JarPath 로 지정한 파일
# 2) 워크스페이스 루트에 "$Version.jar" 이 있는지
# 3) 워크스페이스 내에 버전명을 포함한 jar
# 4) 버전 폴더 내의 *.jar
# 5) APPDATA 내 versions 폴더를 재귀 검색
# 6) 워크스페이스 루트에서 임의의 jar

$jar = $null
if ($JarPath -and (Test-Path $JarPath)) {
    Write-Host "사용자 제공 JarPath 사용: $JarPath"
    $jar = Get-Item -Path $JarPath
}

if (-not $jar) {
    $workspaceNamed = Join-Path $Workspace ("$Version.jar")
    if (Test-Path $workspaceNamed) {
        Write-Host "워크스페이스 루트에서 발견: $workspaceNamed"
        $jar = Get-Item -Path $workspaceNamed
    }
}

if (-not $jar) {
    $matchInWorkspace = Get-ChildItem -Path $Workspace -Recurse -Filter "*$Version*.jar" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($matchInWorkspace) {
        Write-Host "워크스페이스에서 버전명을 포함하는 jar 발견: $($matchInWorkspace.FullName)"
        $jar = $matchInWorkspace
    }
}

if (-not $jar -and $versionPathExists) {
    $jar = Get-ChildItem -Path $versionPath -Filter "*.jar" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($jar) { Write-Host "버전 폴더에서 jar 발견: $($jar.FullName)" }
}

if (-not $jar) {
    $recursive = Get-ChildItem -Path (Join-Path $appdata ".minecraft\versions") -Recurse -Filter "*.jar" -File -ErrorAction SilentlyContinue | Where-Object { $_.Name -like "*$Version*" } | Select-Object -First 1
    if ($recursive) { Write-Host "APPDATA versions 재귀 검색에서 jar 발견: $($recursive.FullName)"; $jar = $recursive }
}

if (-not $jar) {
    # 워크스페이스 루트의 임의의 jar로도 시도
    $anyJar = Get-ChildItem -Path $Workspace -Filter "*.jar" -File -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($anyJar) { Write-Host "워크스페이스 루트에서 임의의 jar 발견: $($anyJar.FullName)"; $jar = $anyJar }
}

if (-not $jar) {
    Write-Error "JAR 파일을 찾을 수 없습니다. 위의 경로들을 확인하세요."
    Write-Host "가능한 해결 방법:"
    Write-Host "  1) JAR 파일을 워크스페이스 루트에 복사하세요: $Workspace\$Version.jar"
    Write-Host "  2) -JarPath 인수로 직접 경로를 지정하세요: -JarPath 'C:\\path\\to\\1.21.11.jar'"
    Write-Host "  3) 또는 APPDATA 내 경로를 확인하세요: $appdata\.minecraft\versions"
    exit 1
}

# 출력 디렉터리 준비
$classesDir = Join-Path $Workspace "classes"
if (Test-Path $classesDir) {
    Write-Host "기존 classes 폴더가 존재합니다. 덮어쓰려면 제거 후 재생성합니다: $classesDir"
    Remove-Item -LiteralPath $classesDir -Recurse -Force
}
New-Item -ItemType Directory -Path $classesDir | Out-Null

# 압축 해제: 다양한 폴백 시도
Write-Host "압축 해제 시도: $($jar.FullName) -> $classesDir"

function Try-ExpandArchive {
    param($src, $dest)
    try {
        Expand-Archive -LiteralPath $src -DestinationPath $dest -Force -ErrorAction Stop
        return $true
    } catch {
        return $false
    }
}

function Try-ZipFileExtract {
    param($src, $dest)
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem -ErrorAction Stop
        [System.IO.Compression.ZipFile]::ExtractToDirectory($src, $dest)
        return $true
    } catch {
        return $false
    }
}

function Try-JarExtract {
    param($src, $dest)
    # java 홈에서 jar.exe 사용 시도
    $jarExe = $null
    if ($env:JAVA_HOME) {
        $candidate = Join-Path $env:JAVA_HOME "bin\jar.exe"
        if (Test-Path $candidate) { $jarExe = $candidate }
    }
    if (-not $jarExe) {
        # common path
        $common = "C:\Program Files\Java"
        if (Test-Path $common) {
            $jdk = Get-ChildItem -Path $common -Directory -ErrorAction SilentlyContinue | Select-Object -First 1
            if ($jdk) {
                $candidate = Join-Path $jdk.FullName "bin\jar.exe"
                if (Test-Path $candidate) { $jarExe = $candidate }
            }
        }
    }
    if ($jarExe) {
        try {
            Push-Location $dest
            & "$jarExe" xf "$src"
            Pop-Location
            return $true
        } catch {
            try { Pop-Location } catch {}
            return $false
        }
    }
    return $false
}

function Try-7zExtract {
    param($src, $dest)
    $seven = Get-Command 7z -ErrorAction SilentlyContinue
    if ($seven) {
        try {
            & 7z x "$src" -o"$dest" -y | Out-Null
            return $true
        } catch {
            return $false
        }
    }
    return $false
}

$extracted = $false

Write-Host "1) PowerShell Expand-Archive 시도..."
if (Try-ExpandArchive -src $jar.FullName -dest $classesDir) { Write-Host "압축 해제 완료(Expand-Archive)."; $extracted = $true }

if (-not $extracted) {
    Write-Host "2) .NET ZipFile 추출 시도..."
    if (Try-ZipFileExtract -src $jar.FullName -dest $classesDir) { Write-Host "압축 해제 완료(.NET ZipFile)."; $extracted = $true }
}

if (-not $extracted) {
    Write-Host "3) JDK jar.exe 추출 시도..."
    if (Try-JarExtract -src $jar.FullName -dest $classesDir) { Write-Host "압축 해제 완료(jar.exe)."; $extracted = $true }
}

if (-not $extracted) {
    Write-Host "4) 7-Zip(7z) 추출 시도..."
    if (Try-7zExtract -src $jar.FullName -dest $classesDir) { Write-Host "압축 해제 완료(7z)."; $extracted = $true }
}

if (-not $extracted) {
    Write-Error "압축 해제 실패: 지원되는 압축 형식이 아니거나 필요한 도구(jar/7z)가 없습니다."
    Write-Host "권장 해결책:"
    Write-Host "  1) 해당 JAR 파일이 손상되지 않았는지 확인하세요. (파일 크기 및 헤더 확인)"
    Write-Host "  2) JDK가 설치되어 있다면 JAVA_HOME을 설정하거나 jar.exe 경로를 사용하여 수동으로 추출하세요."
    Write-Host "     예: & 'C:\\Program Files\\Java\\jdk-17\\bin\\jar.exe' xf '.\\1.21.11.jar'"
    Write-Host "  3) 7-Zip이 설치되어 있으면 '7z x "<jar>" -o"<dest>"' 명령을 사용하세요."
    exit 1
}

Write-Host "다음 단계: 프로젝트에서 제너레이터를 빌드한 뒤 아래처럼 실행하세요."
Write-Host "예: .\\Debug\\generator.exe \"$classesDir\" \"$Workspace/generated\""
Write-Host "(Visual Studio 출력 폴더에 따라 실행 경로는 달라질 수 있습니다.)"
