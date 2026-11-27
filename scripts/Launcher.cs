using System;
using System.Diagnostics;
using System.IO;
using System.Windows.Forms;
using System.Reflection;
using System.Drawing;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

[assembly: AssemblyTitle("Dust Circuit")]
[assembly: AssemblyProduct("Dust Circuit")]
[assembly: AssemblyVersion("1.1.0.0")]

internal static class Launcher
{
    [STAThread]
    private static void Main()
    {
        string game = Path.Combine(AppDomain.CurrentDomain.BaseDirectory, "index.html");
        if (!File.Exists(game))
        {
            MessageBox.Show("Extract the entire Dust Circuit ZIP, then start Dust Circuit.exe from the extracted folder.", "Dust Circuit");
            return;
        }
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        using (GameWindow window = new GameWindow(game))
            Application.Run(window);
    }

    internal static void OpenBrowser(string game)
    {
        string[] roots = {
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),
            Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles),
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData)
        };
        string[] browsers = { @"Microsoft\Edge\Application\msedge.exe", @"Google\Chrome\Application\chrome.exe" };
        try
        {
            string url = new Uri(game).AbsoluteUri;
            foreach (string browser in browsers)
            {
                foreach (string root in roots)
                {
                    string exe = Path.Combine(root, browser);
                    if (!File.Exists(exe)) continue;
                    string arguments = "--app=\"" + url + "\" --window-size=1440,900";
                    Process.Start(new ProcessStartInfo(exe, arguments) { UseShellExecute = false });
                    return;
                }
            }
            Process.Start(new ProcessStartInfo(game) { UseShellExecute = true });
        }
        catch (Exception error)
        {
            MessageBox.Show("Open index.html in a WebGL 2 desktop browser to play.\n\n" + error.Message, "Dust Circuit");
        }
    }
}

internal sealed class GameWindow : Form
{
    private readonly WebView2 view;
    private readonly string entry;
    private Rectangle priorBounds;
    private FormWindowState priorState;

    internal GameWindow(string game)
    {
        entry = game;
        Text = "Dust Circuit — Last Rig Standing";
        Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        BackColor = Color.FromArgb(21, 23, 24);
        StartPosition = FormStartPosition.CenterScreen;
        Rectangle area = Screen.PrimaryScreen.WorkingArea;
        ClientSize = new Size(Math.Min(1440, Math.Max(640, area.Width - 80)), Math.Min(900, Math.Max(400, area.Height - 90)));
        MinimumSize = new Size(640, 420);
        view = new WebView2 { Dock = DockStyle.Fill, DefaultBackgroundColor = BackColor, AllowExternalDrop = false };
        Controls.Add(view);
    }

    protected override async void OnShown(EventArgs args)
    {
        base.OnShown(args);
        try
        {
            string profile = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), "Dust Circuit", "Profile");
            var environment = await CoreWebView2Environment.CreateAsync(null, profile, null);
            if (IsDisposed || Disposing) return;
            await view.EnsureCoreWebView2Async(environment);
            if (IsDisposed || Disposing) return;
            var core = view.CoreWebView2;
            core.Settings.AreDefaultContextMenusEnabled = false;
            core.Settings.IsStatusBarEnabled = false;
            core.Settings.IsZoomControlEnabled = false;
            core.SetVirtualHostNameToFolderMapping("dust-circuit.example", Path.GetDirectoryName(entry), CoreWebView2HostResourceAccessKind.DenyCors);
            core.ContainsFullScreenElementChanged += (sender, e) => SetGameFullscreen(core.ContainsFullScreenElement);
            core.NavigationCompleted += (sender, e) => { if (e.IsSuccess && !IsDisposed) view.Focus(); };
            core.Navigate("https://dust-circuit.example/index.html");
        }
        catch (Exception)
        {
            if (IsDisposed || Disposing) return;
            Launcher.OpenBrowser(entry);
            Close();
        }
    }

    private void SetGameFullscreen(bool enabled)
    {
        if (enabled)
        {
            priorState = WindowState;
            priorBounds = priorState == FormWindowState.Normal ? Bounds : RestoreBounds;
            Rectangle screen = Screen.FromControl(this).Bounds;
            WindowState = FormWindowState.Normal;
            FormBorderStyle = FormBorderStyle.None;
            Bounds = screen;
        }
        else
        {
            FormBorderStyle = FormBorderStyle.Sizable;
            Bounds = priorBounds;
            WindowState = priorState;
        }
    }
}
