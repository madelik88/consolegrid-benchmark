param([switch]$VerifyOnCI)
$ErrorActionPreference = 'Stop'
Set-Location (Split-Path -Parent $PSScriptRoot)
$root = (Get-Location).Path
$sdk = Join-Path ${env:ProgramFiles(x86)} 'Windows Kits\10\bin\10.0.22621.0\x64'
$fxc = Join-Path $sdk 'fxc.exe'
$signTool = Join-Path $sdk 'signtool.exe'
$makeAppx = Join-Path $sdk 'makeappx.exe'
$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
foreach ($file in @($fxc,$signTool,$makeAppx,$vswhere)) {
    if (!(Test-Path $file)) { throw "Required tool missing: $file" }
}
$vs = & $vswhere -latest -products '*' -version '[17.0,18.0)' -requires Microsoft.VisualStudio.ComponentGroup.UWP.VC -property installationPath
if (!$vs) { throw 'Install Visual Studio 2022 with C++ (v143) Universal Windows Platform tools and Windows SDK 10.0.22621.0.' }
$msbuild = Join-Path $vs 'MSBuild\Current\Bin\MSBuild.exe'
function Run-Tool {
    param([string]$Tool, [string[]]$Arguments)
    & $Tool @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Tool exited with code $LASTEXITCODE" }
}
$build = Join-Path $root 'build'
$pkg = Join-Path $build 'packages'
$dist = Join-Path $root 'dist'
# Remove only this project's generated directories.
foreach ($dir in @($build,$dist)) { if(Test-Path $dir){Remove-Item -Recurse -Force $dir} }
New-Item -ItemType Directory -Force $pkg,$dist | Out-Null
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','matmul.cso','shaders\matmul.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','matmul_relu.cso','shaders\matmul_relu.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','matmul_relu_blocked.cso','shaders\matmul_relu_blocked.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','monte_carlo.cso','shaders\monte_carlo.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer1','/O3','/Fo','digits_mlp.cso','shaders\digits_mlp.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer2','/O3','/Fo','digits_layer2.cso','shaders\digits_mlp.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer3','/O3','/Fo','digits_layer3.cso','shaders\digits_mlp.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer1','/O3','/Fo','digits_blocked1.cso','shaders\digits_blocked.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer2','/O3','/Fo','digits_blocked2.cso','shaders\digits_blocked.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer1','/O3','/Fo','digits_int8_1.cso','shaders\digits_int8.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','layer2','/O3','/Fo','digits_int8_2.cso','shaders\digits_int8.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','transformer_ops.cso','shaders\transformer_ops.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','transformer_block.cso','shaders\transformer_block.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','stories260k.cso','shaders\stories260k.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','transformer_stack.cso','shaders\transformer_stack.hlsl')
Run-Tool $fxc @('/nologo','/T','cs_5_1','/E','main','/O3','/Fo','vector_add.cso','shaders\vector_add.hlsl')
Run-Tool $msbuild @('ConsoleGrid.vcxproj','/m','/t:Build','/p:Configuration=Release','/p:Platform=x64','/p:GenerateAppxPackageOnBuild=true','/p:AppxBundle=Never','/p:UapAppxPackageBuildMode=SideloadOnly','/p:AppxPackageSigningEnabled=false',"/p:AppxPackageDir=$pkg\","/bl:$build\compile.binlog")
$apps = @(Get-ChildItem $pkg -Recurse -File | Where-Object { $_.Name -like 'ConsoleGrid*' -and $_.Extension -in @('.appx','.msix') })
if($apps.Count -ne 1){throw "Expected exactly one ConsoleGrid APPX/MSIX, got $($apps.Count). Check build log."}
$app = Join-Path $dist 'ConsoleGrid_Benchmark_0.20.0_x64.appx'
# APPX and MSIX use the same underlying package format; give the unsigned package
# an APPX name for the Xbox Device Portal before signing and validating.
Write-Host "Found unsigned package: $($apps[0].Name)"
Copy-Item $apps[0].FullName $app
# No private key leaves the runner; only the public certificate is distributed.
$cer = Join-Path $dist 'ConsoleGrid_Development.cer'
$cert = New-SelfSignedCertificate -Type Custom -Subject 'CN=ConsoleGrid Development' -KeyUsage DigitalSignature -CertStoreLocation 'Cert:\CurrentUser\My' -TextExtension @('2.5.29.37={text}1.3.6.1.5.5.7.3.3','2.5.29.19={text}') -KeyExportPolicy NonExportable -NotAfter (Get-Date).AddYears(1)
try {
    Export-Certificate -Cert $cert -FilePath $cer | Out-Null
    Run-Tool $signTool @('sign','/fd','SHA256','/s','My','/sha1',$cert.Thumbprint,$app)
    if($VerifyOnCI){
        # Machine store on the disposable hosted Windows runner avoids the interactive
        # CurrentUser Root trust confirmation. Never do this on the user's machine.
        if($env:GITHUB_ACTIONS -ne 'true' -or $env:RUNNER_ENVIRONMENT -ne 'github-hosted'){throw 'VerifyOnCI requires an ephemeral GitHub-hosted runner.'}
        Write-Host 'Trusting this build certificate inside the disposable Windows runner...'
        $certutil = Join-Path $env:SystemRoot 'System32\certutil.exe'
        try {
            Run-Tool $certutil @('-f','-addstore','Root',$cer)
            Write-Host 'Verifying application package signature...'
            Run-Tool $signTool @('verify','/pa','/v',$app)
        } finally {
            Remove-Item "Cert:\LocalMachine\Root\$($cert.Thumbprint)" -ErrorAction SilentlyContinue
        }
    }
} finally { Remove-Item "Cert:\CurrentUser\My\$($cert.Thumbprint)" -ErrorAction SilentlyContinue }
# Confirm package carries a signature using the archive itself.
Add-Type -AssemblyName System.IO.Compression.FileSystem
$archive=[System.IO.Compression.ZipFile]::OpenRead($app)
try {
    if(!$archive.GetEntry('AppxSignature.p7x')){throw 'Missing APPX signature'}
} finally {$archive.Dispose()}
# Extract for validation; never deliver extracted internals.
$unpacked = Join-Path $build 'verify'
Run-Tool $makeAppx @('unpack','/p',$app,'/d',$unpacked,'/o')
foreach ($required in @('ConsoleGrid.exe','matmul.cso','matmul_relu.cso','matmul_relu_blocked.cso','monte_carlo.cso','digits_mlp.cso','digits_layer2.cso','digits_layer3.cso','digits_blocked1.cso','digits_blocked2.cso','digits_int8_1.cso','digits_int8_2.cso','vector_add.cso','transformer_ops.cso','transformer_block.cso','transformer_stack.cso','stories260k.cso','AppxManifest.xml')) {
    if(!(Test-Path (Join-Path $unpacked $required))){throw "Package missing $required"}
}
[xml]$manifest=Get-Content (Join-Path $unpacked 'AppxManifest.xml')
if($manifest.Package.Identity.ProcessorArchitecture -ne 'x64' -or $manifest.Package.Identity.Publisher -ne 'CN=ConsoleGrid Development' -or $manifest.Package.Identity.Version -ne '0.20.0.0'){throw 'Packaged identity mismatch'}
$dependencies = Join-Path $dist 'Dependencies'
New-Item -ItemType Directory -Force $dependencies | Out-Null
$dep = @(Get-ChildItem $pkg -Recurse -Filter '*.appx' | Where-Object { $_.Name -match 'VCLibs.*x64' -and $_.Name -notmatch 'Debug|Desktop' })
if ($dep.Count -eq 0) {
    $vcSdk = Join-Path ${env:ProgramFiles(x86)} 'Microsoft SDKs\Windows Kits\10\ExtensionSDKs\Microsoft.VCLibs\14.0\AppX\Retail\x64'
    if(Test-Path $vcSdk) { $dep = @(Get-ChildItem $vcSdk -Filter '*.appx' | Where-Object { $_.Name -notmatch 'Debug|Desktop' }) }
}
foreach($d in $dep){Copy-Item $d.FullName (Join-Path $dependencies $d.Name) -Force}
if($dep.Count -eq 0 -and ($manifest.Package.Dependencies.PackageDependency | Where-Object {$_.Name -like 'Microsoft.VCLibs*'})){
    throw 'Package requires VCLibs but x64 retail framework APPX was not located.'
}
Copy-Item 'docs/INSTALLAZIONE.md' $dist
Copy-Item 'docs/LAN-TEST.md' $dist
Copy-Item 'tools/lan_probe.py' $dist
Copy-Item 'tools/paired_lan.py' $dist
Copy-Item 'docs/PAIRING.md' $dist
Copy-Item 'tools/remote_gemm.py' $dist
Copy-Item 'docs/REMOTE-GEMM.md' $dist
Copy-Item 'tools/resident_gemm.py' $dist
Copy-Item 'docs/RESIDENT-LAYERS.md' $dist
Copy-Item 'docs/GPU-OPTIMIZATION.md' $dist
Copy-Item 'tools/hybrid_benchmark.py' $dist
Copy-Item 'docs/HYBRID-BENCHMARK.md' $dist
Copy-Item 'tools/persistent_benchmark.py' $dist
Copy-Item 'docs/PERSISTENT-SESSION.md' $dist
Copy-Item 'tools/monte_benchmark.py' $dist
Copy-Item 'tools/monte_session.py' $dist
Copy-Item 'tools/monte_group.py' $dist
Copy-Item 'tools/digits_inference.py' $dist
Copy-Item 'tools/consolegrid.py' $dist
Copy-Item 'tools/stream_benchmark.py' $dist
Copy-Item 'tools/transformer_reference.py' $dist
Copy-Item 'tools/transformer_benchmark.py' $dist
Copy-Item 'tools/transformer_block.py' $dist
Copy-Item 'tools/transformer_stack.py' $dist
Copy-Item 'tools/stories260k.py' $dist
Copy-Item 'docs/STORIES260K.md' $dist
Copy-Item 'docs/TRANSFORMER-STACK.md' $dist
Copy-Item 'docs/TRANSFORMER-BLOCK.md' $dist
Copy-Item 'docs/TRANSFORMER-OPS.md' $dist
Copy-Item 'docs/STREAM-INFERENCE.md' $dist
Copy-Item 'tools/train_digits.py' $dist
Copy-Item 'tools/digits_large_model.json' $dist
Copy-Item 'docs/DIGITS-INFERENCE.md' $dist
Copy-Item 'docs/MONTE-GROUP.md' $dist
Copy-Item 'docs/MONTE-SESSION.md' $dist
Copy-Item 'tools/monte_reference.cpp' $dist
Copy-Item 'docs/MONTE-CARLO.md' $dist
$hashLines = Get-ChildItem $dist -Recurse -File | ForEach-Object {
    $hash=Get-FileHash $_.FullName -Algorithm SHA256
    "$($hash.Hash.ToLower())  $($_.FullName.Substring($dist.Length+1).Replace('\','/'))"
}
$hashLines | Set-Content -Encoding ascii (Join-Path $dist 'SHA256SUMS.txt')
Write-Host "Signed package staged at $dist"

