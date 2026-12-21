# Installs a downloaded update of GIMPCraft once GIMP has quit. GIMP copies this
# script out of itself, together with a file of settings, and starts it right
# before it is gone: see gimp-updater.c.
#
# Taken from Dafin (https://github.com/laur23212/Dafin, GPL version 3), which
# updates itself the same way.
#
# Only ASCII characters here: Windows PowerShell reads a script in the code page
# of the system. The words shown come from the settings, in UTF-8.

param (
    [Parameter(Mandatory = $true)][string]$Settings,
    [switch]$NoWindow
)

$config = [System.IO.File]::ReadAllText($Settings) | ConvertFrom-Json
$processId = $config.pid
$installer = $config.installer
$installDir = $config.installDir
$exe = $config.exe
$text = $config.texts
$work = $config.workDir

# What GIMP and this script tell each other. $running holds this script's process
# ID as long as it works, $windowMarker as long as its window is up: a GIMP opened
# meanwhile quits, and brings the window forward (gimp_updater_yield_to_installer).
$previous = Join-Path $work 'previous'
$marker = Join-Path $work 'started-ok'
$result = Join-Path $work 'install-result'
$running = Join-Path $work 'install-running'
$relaunchRequest = Join-Path $work 'relaunch-after-install'
$windowMarker = Join-Path $work 'install-window'
$copyLog = Join-Path $work 'install-copy.log'
$setupLog = Join-Path $work 'install-setup.log'
$robocopy = Join-Path $env:SystemRoot 'System32\robocopy.exe'

# Installed for everybody, or only for this user? The first needs the permission
# of an administrator, the second must not have it: the update would go to the
# administrator's own folder.
$forEverybody = $false
foreach ($key in (Get-ItemProperty 'HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*', 'HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*' -ErrorAction SilentlyContinue)) {
    if ($key.InstallLocation -and $key.InstallLocation.TrimEnd('\') -eq $installDir.TrimEnd('\')) { $forEverybody = $true }
}

# The name of the program has the version of GIMP in it, so it can change.
function Find-Exe {
    if (-not (Test-Path -LiteralPath $exe)) {
        $script:exe = Join-Path $installDir 'bin\gimp.exe'
    }
}

function Set-Result([string]$value) {
    try { [System.IO.File]::WriteAllText($result, $value) } catch {}
}
try { [System.IO.File]::WriteAllText($running, [string]$PID) } catch {}
try {
Remove-Item -LiteralPath $result -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $windowMarker -Force -ErrorAction SilentlyContinue

# ---- The window -------------------------------------------------------------------------------
# A progress bar while the update installs, fireworks and Open GIMPCraft when it is done. If
# the window cannot be made (no WPF, a locked-down machine), everything below still runs without
# it, exactly as before: $ui stays $null and Pump only sleeps.
$ui = $null
$state = @{
    From = 0.0; To = 0.04; Expect = 3.0; Fraction = 0.0; Target = 0.0; Shown = 0.0
    Clock = [System.Diagnostics.Stopwatch]::StartNew()
    Frame = [System.Diagnostics.Stopwatch]::StartNew(); Last = 0.0
    Finished = $false; Action = $null
    Rockets = New-Object System.Collections.ArrayList
    Sparks = New-Object System.Collections.ArrayList
    Pending = New-Object System.Collections.ArrayList
    Random = New-Object System.Random
}

function Bring-Forward {
    if (-not $ui) { return }
    try {
        $w = $ui.Window
        if ($w.WindowState -eq 'Minimized') { $w.WindowState = 'Normal' }
        $w.Topmost = $true
        $null = $w.Activate()
        $w.Topmost = $false
    } catch {}
}

# Runs the window for a while (animation, clicks), or only waits when there is no window.
function Pump([int]$milliseconds) {
    if (-not $ui) { Start-Sleep -Milliseconds $milliseconds; return }
    if (Test-Path -LiteralPath $relaunchRequest) {
        # GIMP was opened while this works: show where the update is instead.
        Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
        Bring-Forward
    }
    $frame = New-Object System.Windows.Threading.DispatcherFrame
    $timer = New-Object System.Windows.Threading.DispatcherTimer
    $timer.Interval = [System.TimeSpan]::FromMilliseconds($milliseconds)
    $timer.Tag = $frame
    $timer.Add_Tick({ param($s, $e) $s.Stop(); $s.Tag.Continue = $false })
    $timer.Start()
    [System.Windows.Threading.Dispatcher]::PushFrame($frame)
}

# One stretch of the bar: from..to, expected to take about `seconds`. Real progress (Set-Fraction)
# moves it when there is some; otherwise it creeps on its own so it never looks stuck, and stops
# short of the end until the step is really over.
function Set-Step([double]$from, [double]$to, [double]$seconds, [string]$status, [string]$detail) {
    $state.From = $from; $state.To = $to; $state.Expect = [Math]::Max(1.0, $seconds); $state.Fraction = 0.0
    $state.Clock = [System.Diagnostics.Stopwatch]::StartNew()
    if ($state.Target -lt $from) { $state.Target = $from }
    if ($ui) {
        $ui.Status.Text = $status
        $ui.Detail.Text = $detail
    }
}

function Set-Fraction([double]$fraction) {
    if ($fraction -gt 1) { $fraction = 1 }
    if ($fraction -gt $state.Fraction) { $state.Fraction = $fraction }
    $creep = 0.92 * (1 - [Math]::Exp(-$state.Clock.Elapsed.TotalSeconds / $state.Expect))
    $p = [Math]::Max([Math]::Min($state.Fraction, 0.98), $creep)
    $target = $state.From + ($state.To - $state.From) * $p
    if ($target -gt $state.Target) { $state.Target = $target }
}

# Counts how often `Pattern` appears in a log another process is still writing (robocopy's file
# list, the installer's "Dest filename:" lines), reading only what was added since last time.
function Read-Log($watch) {
    try {
        if (-not (Test-Path -LiteralPath $watch.Path)) { return }
        $fs = [System.IO.File]::Open($watch.Path, 'Open', 'Read', 'ReadWrite, Delete')
        try {
            $length = $fs.Length
            if ($length -le $watch.Offset) { return }
            $null = $fs.Seek($watch.Offset, 'Begin')
            $buffer = New-Object byte[] ([int][Math]::Min(4194304, $length - $watch.Offset))
            $read = $fs.Read($buffer, 0, $buffer.Length)
            $watch.Offset += $read
            $chunk = $watch.Carry + [System.Text.Encoding]::GetEncoding(28591).GetString($buffer, 0, $read)
            $found = [regex]::Matches($chunk, $watch.Pattern)
            $watch.Count += $found.Count
            $keep = [Math]::Max(0, $chunk.Length - 64)
            if ($found.Count -gt 0) {
                $end = $found[$found.Count - 1].Index + $found[$found.Count - 1].Length
                if ($end -gt $keep) { $keep = $end }
            }
            $watch.Carry = $chunk.Substring($keep)
        } finally { $fs.Dispose() }
    } catch {}
}

function New-Spark([double]$x, [double]$y, [double]$vx, [double]$vy, [double]$life, [double]$size, $brush, [double]$drag, [double]$gravity) {
    $dot = New-Object System.Windows.Shapes.Ellipse
    $dot.Width = $size; $dot.Height = $size; $dot.Fill = $brush
    [System.Windows.Controls.Canvas]::SetLeft($dot, $x - $size / 2)
    [System.Windows.Controls.Canvas]::SetTop($dot, $y - $size / 2)
    $null = $ui.Sky.Children.Add($dot)
    $null = $state.Sparks.Add(@{ El = $dot; X = $x; Y = $y; VX = $vx; VY = $vy; Life = $life; Max = $life; Size = $size; Drag = $drag; G = $gravity; Grow = 0.0 })
}

function Burst($rocket) {
    $r = $state.Random
    $glow = New-Object System.Windows.Shapes.Ellipse
    $glow.Width = 18; $glow.Height = 18; $glow.Fill = $state.Flash
    [System.Windows.Controls.Canvas]::SetLeft($glow, $rocket.X - 9)
    [System.Windows.Controls.Canvas]::SetTop($glow, $rocket.Y - 9)
    $null = $ui.Sky.Children.Add($glow)
    $null = $state.Sparks.Add(@{ El = $glow; X = $rocket.X; Y = $rocket.Y; VX = 0.0; VY = 0.0; Life = 0.3; Max = 0.3; Size = 18.0; Drag = 0.0; G = 0.0; Grow = 220.0 })
    $count = 28 + $r.Next(8)
    $speed = 95 + $r.Next(55)
    for ($i = 0; $i -lt $count; $i++) {
        $angle = 2 * [Math]::PI * $i / $count + ($r.NextDouble() - 0.5) * 0.25
        $v = $speed * (0.75 + $r.NextDouble() * 0.35)
        $brush = $rocket.Brush
        if ($r.Next(5) -eq 0) { $brush = $state.Brushes[$r.Next($state.Brushes.Count)] }
        New-Spark $rocket.X $rocket.Y ([Math]::Cos($angle) * $v) ([Math]::Sin($angle) * $v) (1.0 + $r.NextDouble() * 0.7) (2.6 + $r.NextDouble() * 1.6) $brush 1.5 95
    }
}

function Start-Fireworks {
    $r = $state.Random
    $width = $ui.Sky.ActualWidth; $height = $ui.Sky.ActualHeight
    if ($width -lt 50) { $width = 468 }
    if ($height -lt 50) { $height = 320 }
    $now = $state.Frame.Elapsed.TotalSeconds
    $times = 0.0, 0.3, 0.62, 0.95, 1.25, 1.6, 1.95, 2.4
    $lane = 0
    foreach ($t in $times) {
        # Spread across the width in a shuffled order so neighbours do not burst together.
        $slot = (($lane * 5) % $times.Count + $r.NextDouble()) / $times.Count
        $lane++
        $null = $state.Pending.Add(@{
            At = $now + $t + $r.NextDouble() * 0.12
            X = $width * (0.12 + 0.76 * $slot)
            Top = $height * (0.12 + $r.NextDouble() * 0.26)
            Bottom = $height + 4
            Brush = $state.Brushes[$r.Next($state.Brushes.Count)]
        })
    }
}

# Every frame: the bar eases toward its target, rockets climb, sparks fall and fade.
function Step-Frame {
    try {
        $now = $state.Frame.Elapsed.TotalSeconds
        $dt = $now - $state.Last
        $state.Last = $now
        if ($dt -gt 0.05) { $dt = 0.05 }
        if ($dt -le 0) { return }

        if ($state.Shown -lt $state.Target) {
            $state.Shown += ($state.Target - $state.Shown) * [Math]::Min(1.0, $dt * 5)
            if ($state.Target - $state.Shown -lt 0.0005) { $state.Shown = $state.Target }
            $ui.Fill.Width = [Math]::Max(0.0, $ui.Track.ActualWidth * $state.Shown)
            $ui.Percent.Text = ('{0}%' -f [int][Math]::Floor($state.Shown * 100 + 0.0001))
        }

        for ($i = $state.Pending.Count - 1; $i -ge 0; $i--) {
            $p = $state.Pending[$i]
            if ($now -lt $p.At) { continue }
            $state.Pending.RemoveAt($i)
            $head = New-Object System.Windows.Shapes.Ellipse
            $head.Width = 4; $head.Height = 4; $head.Fill = $p.Brush
            $null = $ui.Sky.Children.Add($head)
            $null = $state.Rockets.Add(@{ El = $head; X = $p.X; Y = $p.Bottom; From = $p.Bottom; Top = $p.Top; T = 0.0; Brush = $p.Brush })
        }

        for ($i = $state.Rockets.Count - 1; $i -ge 0; $i--) {
            $k = $state.Rockets[$i]
            $k.T += $dt / 0.75
            if ($k.T -ge 1) {
                $ui.Sky.Children.Remove($k.El)
                $state.Rockets.RemoveAt($i)
                Burst $k
                continue
            }
            $ease = 1 - (1 - $k.T) * (1 - $k.T)
            $k.Y = $k.From + ($k.Top - $k.From) * $ease
            $k.X += [Math]::Sin($k.T * 9) * 0.25
            [System.Windows.Controls.Canvas]::SetLeft($k.El, $k.X - 2)
            [System.Windows.Controls.Canvas]::SetTop($k.El, $k.Y - 2)
            # A short trail of embers behind the rocket.
            if ($state.Random.Next(2) -eq 0) { New-Spark $k.X ($k.Y + 3) (($state.Random.NextDouble() - 0.5) * 12) 18 0.32 2.0 $k.Brush 0 0 }
        }

        for ($i = $state.Sparks.Count - 1; $i -ge 0; $i--) {
            $s = $state.Sparks[$i]
            $s.Life -= $dt
            if ($s.Life -le 0) {
                $ui.Sky.Children.Remove($s.El)
                $state.Sparks.RemoveAt($i)
                continue
            }
            $slow = [Math]::Max(0.0, 1 - $s.Drag * $dt)
            $s.VX *= $slow
            $s.VY = $s.VY * $slow + $s.G * $dt
            $s.X += $s.VX * $dt
            $s.Y += $s.VY * $dt
            $left = $s.Life / $s.Max
            $s.El.Opacity = [Math]::Min(1.0, $left * 1.4)
            $size = $s.Size
            if ($s.Grow -gt 0) {
                $size = $s.Size + $s.Grow * (1 - $left) * 0.3
                $s.El.Width = $size; $s.El.Height = $size
            }
            [System.Windows.Controls.Canvas]::SetLeft($s.El, $s.X - $size / 2)
            [System.Windows.Controls.Canvas]::SetTop($s.El, $s.Y - $size / 2)
        }
    } catch {}
}

# The end of the install, in the window: the bar full (or the reason it is not), the buttons.
function Show-End([string]$title, [string]$status, [string]$detail, [bool]$celebrate) {
    $state.Finished = $true
    if (-not $ui) { return }
    try {
    if ($celebrate) {
        $state.Target = 1.0
        $state.Shown = 1.0
        $ui.Fill.Width = $ui.Track.ActualWidth
        $ui.Percent.Text = '100%'
    } else {
        $ui.Fill.Background = New-Object System.Windows.Media.SolidColorBrush ([System.Windows.Media.ColorConverter]::ConvertFromString('#C9474C'))
        $ui.Percent.Text = ''
    }
    $ui.Shine.Visibility = 'Collapsed'
    $ui.Title.Text = $title
    $ui.Status.Text = $status
    $ui.Detail.Text = $detail
    $ui.Subtitle.Text = ''
    $ui.MinButton.Visibility = 'Collapsed'
    $ui.OpenButton.Visibility = 'Visible'
    $ui.CloseButton.Visibility = 'Visible'
    # Enter opens, Esc closes; only now, so neither does anything while the update installs.
    $ui.OpenButton.IsDefault = $true
    $ui.CloseButton.IsCancel = $true
    Bring-Forward
    $null = $ui.OpenButton.Focus()
    if ($celebrate) { Start-Fireworks }
    } catch {}
}

function Get-Running {
    Get-Process -Name ([System.IO.Path]::GetFileNameWithoutExtension($exe)) -ErrorAction SilentlyContinue |
        Where-Object { $_.Path -eq $exe }
}

# Waits for Open GIMPCraft or Close. GIMP opened some other way (Start menu, an image) counts as
# Open. Returns $true when GIMP is (to be) running.
function Wait-Choice {
    if (-not $ui) { return $false }
    $tick = 0
    while (-not $state.Action) {
        Pump 120
        $tick++
        if ($tick % 5 -eq 0) {
            # This install's own exe only, not another GIMP that has the same name.
            $mine = Get-Running
            if ($mine) { $state.Action = 'running' }
        }
    }
    $action = $state.Action
    try { [System.Windows.Media.CompositionTarget]::remove_Rendering($state.Renderer) } catch {}
    try { $ui.Window.Hide(); $ui.Window.Close() } catch {}
    if ($action -eq 'open') {
        # Started from here, not by the installer (which may run as administrator): GIMP runs at
        # the normal level, so drag and drop from File Explorer works.
        Start-Process -FilePath $exe
        return $true
    }
    return ($action -eq 'running')
}

# The new copy has to say it started (the marker it writes 8 s in). If it is gone without saying
# so, the kept version is copied back and started.
function Watch-NewCopy {
    $seen = $false
    for ($i = 0; $i -lt 60; $i++) {
        if (Test-Path -LiteralPath $marker) { return }
        if (Get-Running) { $seen = $true }
        elseif ($seen) { break }
        Start-Sleep -Seconds 1
    }
    if (Test-Path -LiteralPath $marker) { return }
    # Still running but slow to say so: leave it. Only a copy that is gone is rolled back.
    if (Get-Running) { return }
    if (Test-Path -LiteralPath $previous) {
        try {
            $copyArgs = '"' + $previous + '" "' + $installDir + '" /MIR /R:1 /W:1 /NFL /NDL /NJH /NJS /NP'
            $options = @{ FilePath = $robocopy; ArgumentList = $copyArgs; Wait = $true; WindowStyle = 'Hidden' }
            if ($forEverybody) { $options.Verb = 'RunAs' }
            Start-Process @options -ErrorAction Stop
            Find-Exe
            Set-Result 'rolledback'
            Start-Process -FilePath $exe
        } catch {}
    }
}

try {
    if ($NoWindow) { throw 'no window' }
    Add-Type -AssemblyName PresentationFramework, PresentationCore, WindowsBase, System.Drawing -ErrorAction Stop
    [xml]$xaml = @'
<Window xmlns="http://schemas.microsoft.com/winfx/2006/xaml/presentation"
        xmlns:x="http://schemas.microsoft.com/winfx/2006/xaml"
        Width="500" Height="352" WindowStyle="None" AllowsTransparency="True" Background="Transparent"
        ResizeMode="NoResize" WindowStartupLocation="CenterScreen" ShowInTaskbar="True"
        FontFamily="Segoe UI Variable Text, Segoe UI" UseLayoutRounding="True" SnapsToDevicePixels="True"
        TextOptions.TextFormattingMode="Display">
  <Window.Resources>
    <Style x:Key="Pill" TargetType="Button">
      <Setter Property="Foreground" Value="#E8EDF5"/>
      <Setter Property="Background" Value="#252E44"/>
      <Setter Property="FontSize" Value="13.5"/>
      <Setter Property="FontWeight" Value="SemiBold"/>
      <Setter Property="Padding" Value="22,9"/>
      <Setter Property="Margin" Value="10,0,0,0"/>
      <Setter Property="Cursor" Value="Hand"/>
      <Setter Property="FocusVisualStyle" Value="{x:Null}"/>
      <Setter Property="Template">
        <Setter.Value>
          <ControlTemplate TargetType="Button">
            <Border x:Name="Bg" Background="{TemplateBinding Background}" CornerRadius="10"
                    Padding="{TemplateBinding Padding}">
              <ContentPresenter HorizontalAlignment="Center" VerticalAlignment="Center"/>
            </Border>
            <ControlTemplate.Triggers>
              <Trigger Property="IsMouseOver" Value="True"><Setter TargetName="Bg" Property="Opacity" Value="0.86"/></Trigger>
              <Trigger Property="IsPressed" Value="True"><Setter TargetName="Bg" Property="Opacity" Value="0.7"/></Trigger>
            </ControlTemplate.Triggers>
          </ControlTemplate>
        </Setter.Value>
      </Setter>
    </Style>
  </Window.Resources>
  <Grid>
  <!-- The shadow has a layer of its own, so the fireworks never redraw it. -->
  <Border CornerRadius="18" Margin="16" Background="#0E131F">
    <Border.Effect>
      <DropShadowEffect BlurRadius="26" ShadowDepth="5" Opacity="0.55" Color="#000000"/>
    </Border.Effect>
  </Border>
  <Border x:Name="Card" CornerRadius="18" BorderThickness="1" BorderBrush="#2C3650" Margin="16">
    <Border.Background>
      <LinearGradientBrush StartPoint="0,0" EndPoint="0.4,1">
        <GradientStop Color="#1B2337" Offset="0"/>
        <GradientStop Color="#0E131F" Offset="1"/>
      </LinearGradientBrush>
    </Border.Background>
    <Grid>
      <Canvas x:Name="Sky" IsHitTestVisible="False" ClipToBounds="True"/>
      <Button x:Name="MinButton" Content="&#x2013;" HorizontalAlignment="Right" VerticalAlignment="Top"
              Margin="0,10,12,0" Width="30" Height="26" FontSize="14" Foreground="#7F8AA3" Cursor="Hand"
              FocusVisualStyle="{x:Null}">
        <Button.Template>
          <ControlTemplate TargetType="Button">
            <Border x:Name="Bg" Background="Transparent" CornerRadius="7">
              <ContentPresenter HorizontalAlignment="Center" VerticalAlignment="Center"/>
            </Border>
            <ControlTemplate.Triggers>
              <Trigger Property="IsMouseOver" Value="True"><Setter TargetName="Bg" Property="Background" Value="#26304A"/></Trigger>
            </ControlTemplate.Triggers>
          </ControlTemplate>
        </Button.Template>
      </Button>
      <Grid Margin="30,26,30,24">
        <Grid.RowDefinitions>
          <RowDefinition Height="Auto"/>
          <RowDefinition Height="*"/>
          <RowDefinition Height="Auto"/>
          <RowDefinition Height="Auto"/>
          <RowDefinition Height="Auto"/>
          <RowDefinition Height="Auto"/>
        </Grid.RowDefinitions>
        <StackPanel Orientation="Horizontal" Grid.Row="0">
          <Border Width="52" Height="52" CornerRadius="14" Background="#1F2940" Margin="0,0,16,0">
            <Image x:Name="Logo" Width="38" Height="38" RenderOptions.BitmapScalingMode="HighQuality"/>
          </Border>
          <StackPanel VerticalAlignment="Center">
            <TextBlock x:Name="Title" FontSize="21" FontWeight="SemiBold" Foreground="#F4F7FB"/>
            <TextBlock x:Name="Subtitle" FontSize="12.5" Foreground="#8C97AD" Margin="0,3,0,0"/>
          </StackPanel>
        </StackPanel>
        <Grid Grid.Row="2" Margin="0,0,0,10">
          <TextBlock x:Name="Status" FontSize="13.5" Foreground="#D9E0EC" TextTrimming="CharacterEllipsis" Margin="0,0,56,0"/>
          <TextBlock x:Name="Percent" FontSize="13.5" FontWeight="SemiBold" Foreground="#F4F7FB" HorizontalAlignment="Right"/>
        </Grid>
        <Border x:Name="Track" Grid.Row="3" Height="10" CornerRadius="5" Background="#232C42">
          <Border x:Name="Fill" HorizontalAlignment="Left" Width="0" CornerRadius="5" ClipToBounds="True">
            <Border.Background>
              <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                <GradientStop Color="#30C48D" Offset="0"/>
                <GradientStop Color="#3E9BFF" Offset="1"/>
              </LinearGradientBrush>
            </Border.Background>
            <Rectangle x:Name="Shine">
              <Rectangle.Fill>
                <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                  <LinearGradientBrush.RelativeTransform>
                    <TranslateTransform X="-1"/>
                  </LinearGradientBrush.RelativeTransform>
                  <GradientStop Color="#00FFFFFF" Offset="0.25"/>
                  <GradientStop Color="#66FFFFFF" Offset="0.5"/>
                  <GradientStop Color="#00FFFFFF" Offset="0.75"/>
                </LinearGradientBrush>
              </Rectangle.Fill>
              <Rectangle.Triggers>
                <EventTrigger RoutedEvent="FrameworkElement.Loaded">
                  <BeginStoryboard>
                    <Storyboard RepeatBehavior="Forever">
                      <DoubleAnimation Storyboard.TargetProperty="(Rectangle.Fill).(Brush.RelativeTransform).(TranslateTransform.X)"
                                       From="-1" To="1" Duration="0:0:1.8"/>
                    </Storyboard>
                  </BeginStoryboard>
                </EventTrigger>
              </Rectangle.Triggers>
            </Rectangle>
          </Border>
        </Border>
        <TextBlock x:Name="Detail" Grid.Row="4" FontSize="12" Foreground="#77839B" TextWrapping="Wrap" Margin="0,10,0,0" MinHeight="32"/>
        <StackPanel Grid.Row="5" Orientation="Horizontal" HorizontalAlignment="Right" Margin="0,12,0,0">
          <Button x:Name="CloseButton" Style="{StaticResource Pill}" Visibility="Collapsed"/>
          <Button x:Name="OpenButton" Style="{StaticResource Pill}" Visibility="Collapsed" Foreground="#FFFFFF">
            <Button.Background>
              <LinearGradientBrush StartPoint="0,0" EndPoint="1,0">
                <GradientStop Color="#2BB884" Offset="0"/>
                <GradientStop Color="#3A8DF0" Offset="1"/>
              </LinearGradientBrush>
            </Button.Background>
          </Button>
        </StackPanel>
      </Grid>
    </Grid>
  </Border>
  </Grid>
</Window>
'@
    $window = [System.Windows.Markup.XamlReader]::Load((New-Object System.Xml.XmlNodeReader $xaml))
    $ui = @{ Window = $window }
    foreach ($name in 'Card', 'Sky', 'MinButton', 'Logo', 'Title', 'Subtitle', 'Status', 'Percent',
                      'Track', 'Fill', 'Shine', 'Detail', 'CloseButton', 'OpenButton') {
        $ui[$name] = $window.FindName($name)
    }
    $window.Title = $text.Title
    $ui.Title.Text = $text.Title
    $ui.Subtitle.Text = $text.Subtitle
    $ui.Status.Text = $text.Closing
    $ui.Percent.Text = '0%'
    $ui.OpenButton.Content = $text.Open
    $ui.CloseButton.Content = $text.Close
    $ui.MinButton.ToolTip = $text.Minimize
    try {
        $image = New-Object System.Windows.Media.Imaging.BitmapImage
        $image.BeginInit()
        $image.CacheOption = [System.Windows.Media.Imaging.BitmapCacheOption]::OnLoad
        $stream = New-Object System.IO.MemoryStream
        ([System.Drawing.Icon]::ExtractAssociatedIcon($exe)).ToBitmap().Save($stream, [System.Drawing.Imaging.ImageFormat]::Png)
        $stream.Position = 0
        $image.StreamSource = $stream
        $image.EndInit()
        $ui.Logo.Source = $image
        $window.Icon = $image
    } catch {}
    $palette = '#F8B81C', '#E5484D', '#3E9BFF', '#30C48D', '#B26BFF', '#FF7AC6', '#FFE9A8'
    $state.Brushes = @(foreach ($hex in $palette) {
        $brush = New-Object System.Windows.Media.SolidColorBrush ([System.Windows.Media.ColorConverter]::ConvertFromString($hex))
        $brush.Freeze()
        $brush
    })
    $flash = New-Object System.Windows.Media.RadialGradientBrush
    $flashInner = [System.Windows.Media.ColorConverter]::ConvertFromString('#CCFFFFFF')
    $flashOuter = [System.Windows.Media.ColorConverter]::ConvertFromString('#00FFFFFF')
    $flash.GradientStops.Add((New-Object System.Windows.Media.GradientStop -ArgumentList $flashInner, 0.0))
    $flash.GradientStops.Add((New-Object System.Windows.Media.GradientStop -ArgumentList $flashOuter, 1.0))
    $flash.Freeze()
    $state.Flash = $flash

    $ui.Card.Add_MouseLeftButtonDown({ param($s, $e) try { [System.Windows.Window]::GetWindow($s).DragMove() } catch {} })
    $ui.MinButton.Add_Click({ param($s, $e) [System.Windows.Window]::GetWindow($s).WindowState = 'Minimized' })
    $ui.OpenButton.Add_Click({ $state.Action = 'open' })
    $ui.CloseButton.Add_Click({ $state.Action = 'close' })
    # Closing the window in the middle of the install would leave nobody to report how it went:
    # it goes to the taskbar instead. Once the install is over, closing is the same as Close.
    $window.Add_Closing({
        param($s, $e)
        if ($state.Finished) { if (-not $state.Action) { $state.Action = 'close' } }
        else { $e.Cancel = $true; $s.WindowState = 'Minimized' }
    })
    $state.Renderer = [System.EventHandler]{ param($s, $e) Step-Frame }
    [System.Windows.Media.CompositionTarget]::add_Rendering($state.Renderer)
    $window.Show()
    Bring-Forward
    try { [System.IO.File]::WriteAllText($windowMarker, [string]$PID) } catch {}
} catch {
    $ui = $null
}

# ---- 1. GIMP closes ---------------------------------------------------------------------------
Set-Step 0.0 0.04 3 $text.Closing ''
while (Get-Process -Id $processId -ErrorAction SilentlyContinue) {
    Pump 200
    Set-Fraction 0
}

# ---- 2. Keep the version being replaced, so a copy that will not start can be put back --------
$total = 0
try { foreach ($f in [System.IO.Directory]::EnumerateFiles($installDir, '*', 'AllDirectories')) { $total++ } } catch {}
if ($total -lt 1) { $total = 1 }
Set-Step 0.04 0.30 ([Math]::Max(4, $total / 900)) $text.Backup $text.BackupDetail
Remove-Item -LiteralPath $copyLog -Force -ErrorAction SilentlyContinue
$copyWatch = @{ Path = $copyLog; Offset = 0; Carry = ''; Count = 0; Pattern = "`n" }
try {
    $copyArgs = '"' + $installDir + '" "' + $previous + '" /MIR /R:1 /W:1 /V /FP /NDL /NJH /NJS /NP /NC /NS /LOG:"' + $copyLog + '"'
    $copy = Start-Process -FilePath $robocopy -ArgumentList $copyArgs -WindowStyle Hidden -PassThru -ErrorAction Stop
    while (-not $copy.HasExited) {
        Pump 150
        Read-Log $copyWatch
        Set-Fraction ($copyWatch.Count / $total)
    }
} catch {}
Remove-Item -LiteralPath $copyLog -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $marker -Force -ErrorAction SilentlyContinue

# ---- 3. The installer (the Windows permission prompt first, if it needs one) -------------------
# The file was checked when it was downloaded, but that may be days ago.
$sha256 = ''
# Not with Get-FileHash: Windows PowerShell does not find it when GIMP was started from the newer
# PowerShell, whose modules it is then given.
try {
    $stream = [System.IO.File]::OpenRead($installer)
    try {
        $hasher = [System.Security.Cryptography.SHA256]::Create()
        $sha256 = [System.BitConverter]::ToString($hasher.ComputeHash($stream)).Replace('-', '')
    } finally { $stream.Dispose() }
} catch {}
if ($sha256 -ne $config.sha256) {
    Set-Result 'failed:changed'
    Remove-Item -LiteralPath $installer -Force -ErrorAction SilentlyContinue
    Show-End $text.FailedTitle $text.Failed $text.FailedStartDetail $false
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
if ($forEverybody) { Set-Step 0.30 0.32 2 $text.Permission $text.PermissionDetail }
Bring-Forward
Pump 60
Remove-Item -LiteralPath $setupLog -Force -ErrorAction SilentlyContinue
$setupArgs = @('/VERYSILENT', '/SUPPRESSMSGBOXES', '/NORESTART', ('/LOG="' + $setupLog + '"'))
$options = @{ FilePath = $installer; PassThru = $true }
if ($forEverybody) {
    $setupArgs += '/ALLUSERS'
    $options.Verb = 'RunAs'
} else {
    $setupArgs += '/CURRENTUSER'
}
$options.ArgumentList = $setupArgs
$code = 0
try {
    $setup = Start-Process @options -ErrorAction Stop
    $null = $setup.Handle
    Set-Step 0.32 0.97 ([Math]::Max(8, $total / 250)) $text.Installing $text.InstallingDetail
    $setupWatch = @{ Path = $setupLog; Offset = 0; Carry = ''; Count = 0; Pattern = 'Dest filename:' }
    while (-not $setup.HasExited) {
        Pump 150
        Read-Log $setupWatch
        Set-Fraction ($setupWatch.Count / $total)
    }
    $setup.WaitForExit()
    if ($setup.ExitCode -ne $null) { $code = $setup.ExitCode }
} catch {
    # 1223: the Windows permission prompt was declined.
    $native = 0
    if ($_.Exception.InnerException -is [System.ComponentModel.Win32Exception]) {
        $native = $_.Exception.InnerException.NativeErrorCode
    }
    if ($native -eq 1223 -or $_.Exception.Message -match 'cancel') {
        Set-Result 'cancelled'
        Show-End $text.CancelledTitle $text.Cancelled $text.CancelledDetail $false
    } else {
        Set-Result 'failed:start'
        Show-End $text.FailedTitle $text.Failed $text.FailedStartDetail $false
    }
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
Remove-Item -LiteralPath $setupLog -Force -ErrorAction SilentlyContinue
if ($code -ne 0) {
    Set-Result ('failed:' + $code)
    Show-End $text.FailedTitle $text.Failed ($text.FailedDetail.Replace('{code}', [string]$code)) $false
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    $null = Wait-Choice
    exit 1
}
Set-Result 'ok'
Find-Exe
# Installed: the copy started from here on is the new one, not a start to hold back.
Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
Remove-Item -LiteralPath $installer -Force -ErrorAction SilentlyContinue

# ---- 4. Done: fireworks and Open GIMPCraft ----------------------------------------------------
if ($ui) {
    Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
    Show-End $text.DoneTitle $text.Done $text.DoneDetail $true
    if (Wait-Choice) { Watch-NewCopy }
    exit 0
}
# Without the window, GIMP is only started if that was asked for: by "Restart and Update Now", or
# by opening GIMP meanwhile.
if ($config.relaunch -or (Test-Path -LiteralPath $relaunchRequest)) {
    Remove-Item -LiteralPath $relaunchRequest -Force -ErrorAction SilentlyContinue
    Start-Process -FilePath $exe
    Watch-NewCopy
}
} finally {
    Remove-Item -LiteralPath $running -Force -ErrorAction SilentlyContinue
    Remove-Item -LiteralPath $windowMarker -Force -ErrorAction SilentlyContinue
}
