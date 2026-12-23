# Shared read-only machine ownership checks, explicitly use native registry view.
function Get-SY85InstallOwnership {
    $base=[Microsoft.Win32.RegistryKey]::OpenBaseKey([Microsoft.Win32.RegistryHive]::LocalMachine,[Microsoft.Win32.RegistryView]::Registry64)
    $owner=$null; $registration=$null
    try{
        $owner=$base.OpenSubKey('Software\SY85Studio\Installer')
        $registration=$base.OpenSubKey('Software\Microsoft\Windows\CurrentVersion\Uninstall\SY85Studio.Windows_is1')
        $values=@{}
        if($owner){foreach($name in $owner.GetValueNames()){$values[$name]=$owner.GetValue($name)}}
        [pscustomobject]@{OwnerPresent=($null -ne $owner); RegistrationPresent=($null -ne $registration); Values=$values; UninstallString=$(if($registration){$registration.GetValue('UninstallString')})}
    }finally{
        if($owner){$owner.Dispose()}
        if($registration){$registration.Dispose()}
        $base.Dispose()
    }
}
