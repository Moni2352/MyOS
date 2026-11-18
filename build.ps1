$ErrorActionPreference = "Stop"

# Navigate to the project directory
Set-Location $PSScriptRoot

Write-Host "`n[1/6] Preparing build directory..." -ForegroundColor Cyan

New-Item -ItemType Directory -Force build | Out-Null

Write-Host "`n[2/6] Compiling kernel..." -ForegroundColor Cyan

$objects = @()

# C files
Get-ChildItem src -Filter *.c | ForEach-Object {
    $obj = "build/$($_.Name).o"

    clang --target=x86_64-unknown-none-elf `
        -std=c11 `
        -ffreestanding `
        -fno-stack-protector `
        -fno-pic `
        -mno-red-zone `
        -mno-sse -mno-mmx `
        -mcmodel=kernel `
        -Wall -Wextra `
        -Iinclude `
        -c $_.FullName `
        -o $obj

    if ($LASTEXITCODE -ne 0) {
        throw "Compilation failed for $($_.Name)."
    }

    $objects += $obj
}

# Assembly files
Get-ChildItem src -Filter *.S | ForEach-Object {
    $obj = "build/$($_.Name).o"

    clang --target=x86_64-unknown-none-elf `
        -c $_.FullName `
        -o $obj

    if ($LASTEXITCODE -ne 0) {
        throw "Assembly failed for $($_.Name)."
    }

    $objects += $obj
}

Write-Host "Objects: $($objects -join ', ')"

Write-Host "`n[3/6] Linking kernel..." -ForegroundColor Cyan

clang --target=x86_64-unknown-none-elf `
    -fuse-ld=lld `
    -nostdlib `
    "-Wl,-T,linker.ld" `
    "-Wl,-z,max-page-size=0x1000" `
    -o build/kernel.elf `
    $objects

if ($LASTEXITCODE -ne 0) {
    throw "Kernel linking failed."
}

Write-Host "`n[4/6] Copying kernel into ISO directory..." -ForegroundColor Cyan

Copy-Item build/kernel.elf iso_root/boot/kernel.elf -Force

Write-Host "`n[5/6] Creating ISO..." -ForegroundColor Cyan

$Xorriso = "C:\msys64\usr\bin\xorriso.exe"

& $Xorriso -as mkisofs -R -r -J `
    -b boot/limine-bios-cd.bin `
    -no-emul-boot `
    -boot-load-size 4 `
    -boot-info-table `
    --efi-boot boot/limine-uefi-cd.bin `
    -efi-boot-part `
    --efi-boot-image `
    --protective-msdos-label `
    iso_root -o build/MyOS.iso

if ($LASTEXITCODE -ne 0) {
    throw "ISO creation failed."
}

Write-Host "`n[6/6] Installing Limine BIOS bootloader..." -ForegroundColor Cyan

& ".\tools\limine\limine-tool-windows-x86\limine.exe" bios-install build/MyOS.iso

if ($LASTEXITCODE -ne 0) {
    throw "Limine BIOS installation failed."
}

Write-Host "`nBUILD SUCCESSFUL!" -ForegroundColor Green
Write-Host "Output: $PSScriptRoot\build\MyOS.iso"

Write-Host "Executing ISO"
qemu-system-x86_64 -machine q35 -m 256M -cdrom build\MyOS.iso -boot order=d -serial file:build\serial.log