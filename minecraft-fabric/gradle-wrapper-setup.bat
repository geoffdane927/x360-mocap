@echo off
setlocal
where gradle >nul 2>nul
if errorlevel 1 (
  echo Gradle 8.6 is required. Install Gradle, then run this script again.
  echo Alternatively, download the built JAR from the repository's GitHub Actions artifact.
  pause
  exit /b 1
)
gradle wrapper --gradle-version 8.6
if errorlevel 1 pause
