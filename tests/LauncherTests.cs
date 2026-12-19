using System;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
using System.Threading;
using System.Windows.Forms;

namespace PartyExpanded
{
    internal static class LauncherTests
    {
        static void Check(bool success)
        {
            if (!success) throw new Exception("Unexpected launcher behavior.");
        }

        [STAThread]
        static void Main(string[] args)
        {
            string folder = Path.GetFullPath("build");
            Version installed = UpdateInstall.InstalledVersion(folder);
            Check(installed != null);
            if (args.Contains("--live"))
            {
                ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
                var latest = UpdateFeed.LatestAsync(CancellationToken.None).GetAwaiter().GetResult();
                Console.WriteLine("Installed {0}, GitHub {1}, verified package listed {2}, newer {3}",
                    installed, latest.Tag, latest.CanInstall, latest.Version > installed);
                return;
            }
            UpdateFeedTests.Run();
            UpdateInstallTests.Run();
            var standalone = Launch.Game(folder, new string[0]);
            Check(standalone.UseShellExecute && standalone.FileName == "steam://rungameid/5711280");
            string exe = Path.Combine(folder, "VampireParty.exe");
            var steam = Launch.Game(folder, new[] { "--steam", exe, "-screen-width", "1280", @"two words\" });
            Check(!steam.UseShellExecute && steam.FileName == exe && steam.WorkingDirectory == folder &&
                steam.Arguments == "\"-screen-width\" \"1280\" \"two words\\\\\"");
            try
            {
                Launch.Game(folder, new[] { "--steam", Path.Combine(folder, "Other.exe") });
                throw new Exception("Unexpected executable allowed.");
            }
            catch (ArgumentException) { }
            if (args.Contains("--preview"))
            {
                Application.EnableVisualStyles();
                using (var form = new Launcher(folder, standalone))
                {
                    form.Opacity = 0;
                    form.ShowInTaskbar = false;
                    form.Show();
                    Button update = form.Controls.OfType<Button>().Single(b => b.Text == "Update and play");
                    var future = new Version(installed.Major, installed.Minor, installed.Build + 1, 0);
                    form.ShowRelease(installed, null);
                    Check(!update.Enabled);
                    form.ShowRelease(installed, new UpdateRelease(installed, "v" + installed.ToString(3), "", "hash"));
                    Check(!update.Enabled);
                    form.ShowRelease(installed, new UpdateRelease(future, "v" + future.ToString(3), ""));
                    Check(!update.Enabled);
                    form.ShowRelease(installed, new UpdateRelease(future, "v" + future.ToString(3), "", "hash"));
                    Check(update.Enabled);
                    using (var bitmap = new Bitmap(form.Width, form.Height))
                    {
                        form.DrawToBitmap(bitmap, new Rectangle(0, 0, form.Width, form.Height));
                        bitmap.Save(Path.Combine(folder, "launcher.png"), System.Drawing.Imaging.ImageFormat.Png);
                    }
                }
            }
            Console.WriteLine("Release feed, Steam arguments and launcher checks passed.");
        }
    }
}
