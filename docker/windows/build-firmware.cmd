@echo off
setlocal EnableExtensions EnableDelayedExpansion

rem ==== Infinity ESC Core - One-click desktop build (Windows .cmd) ====
rem Uses a single Docker Hub repository with tags (slotracingclub/infinity:<tag>)

rem ---- 1) Docker available? ---------------------------------------------------
where docker >nul 2>nul || (echo [error] Docker not found in PATH.& pause & exit /b 1)
docker info >nul 2>nul || (echo [error] Docker Desktop is not running.& pause & exit /b 1)

rem ---- 2) Output folder (C:\InfinityRacing\firmware or fallback) --------------
set "OUTDIR=C:\InfinityRacing\firmware"
mkdir "C:\InfinityRacing" >nul 2>nul
mkdir "C:\InfinityRacing\firmware" >nul 2>nul
if not exist "C:\InfinityRacing\firmware" (
  set "OUTDIR=%USERPROFILE%\InfinityRacing\firmware"
  mkdir "%USERPROFILE%\InfinityRacing" >nul 2>nul
  mkdir "%USERPROFILE%\InfinityRacing\firmware" >nul 2>nul
)
if not exist "%OUTDIR%" (echo [error] Could not create output folder.& pause & exit /b 1)
echo [info] Output folder: %OUTDIR%

rem ---- 3) Choose image: single repo + tag ------------------------------------
set "IMAGE_REPO=slotracingclub/infinity"
set "IMAGE_TAG=builder-esc-latest"
set "FULL_IMAGE=%IMAGE_REPO%:%IMAGE_TAG%"

echo [info] Pulling %FULL_IMAGE% ...
docker pull %FULL_IMAGE% >nul 2>nul
if errorlevel 1 (
  rem Fallback: build local image from docker/Dockerfile if present
  set "FULL_IMAGE=infinity-esc-core-builder:debian"
  if exist "%~dp0..\docker\Dockerfile" (
    echo [info] Prebuilt tag not found. Building local image from docker\Dockerfile...
    pushd "%~dp0..\"
    docker build -t %FULL_IMAGE% -f docker\Dockerfile . || (
      echo [error] Local image build failed.
      popd & pause & exit /b 1
    )
    popd
  ) else (
    echo [error] Prebuilt tag not found and no local Dockerfile to build.
    echo        Please try again later or contact support.
    pause & exit /b 1
  )
) else (
  echo [ok] Pulled %FULL_IMAGE%
)

rem ---- 4) Run container in clone-mode (fetch latest ref) ----------------------
set "REPO_URL=https://gitlab.com/slotracing/infinity-racing/infinity-esc/infinity-esc-core.git"
set "GIT_REF_TYPE=branch"   rem branch|tag|sha
set "GIT_REF=latest"        rem 'latest' or concrete (e.g. v1.1.0-dev)
set "GIT_TAG_GLOB=v*"
set "GIT_DEPTH=1"

set "BOARDS=auto"
set "BUILD_MODES=standard,performance"
set "BUILD_TYPE=Release"
set "CMAKE_GENERATOR=Ninja"
set "CMAKE_BUILD_PROFILE_VAR=CORE_BUILD_PROFILE"

echo [info] Building firmware (this may take a few minutes)...
docker run --rm ^
  --network=bridge ^
  --read-only ^
  --tmpfs /tmp:rw,noexec,nosuid,size=64m ^
  --cap-drop ALL ^
  --security-opt no-new-privileges:true ^
  --pids-limit 512 ^
  --memory 2g --cpus 2.0 ^
  -v "%OUTDIR%:/output" ^
  -e SOURCE_MODE=clone ^
  -e REPO_URL="%REPO_URL%" ^
  -e GIT_REF_TYPE="%GIT_REF_TYPE%" ^
  -e GIT_REF="%GIT_REF%" ^
  -e GIT_TAG_GLOB="%GIT_TAG_GLOB%" ^
  -e GIT_DEPTH="%GIT_DEPTH%" ^
  -e BOARDS="%BOARDS%" ^
  -e BUILD_MODES="%BUILD_MODES%" ^
  -e BUILD_TYPE="%BUILD_TYPE%" ^
  -e CMAKE_GENERATOR="%CMAKE_GENERATOR%" ^
  -e CMAKE_BUILD_PROFILE_VAR="%CMAKE_BUILD_PROFILE_VAR%" ^
  -e OUTPUT_DIR="/output" ^
  %FULL_IMAGE%

if errorlevel 1 (
  echo [error] Build failed. See Docker Desktop -> Containers for logs.
  pause & exit /b 1
)

echo [ok] Firmware artifacts are in: %OUTDIR%
start "" "%OUTDIR%"
echo Done.
pause
exit /b 0
