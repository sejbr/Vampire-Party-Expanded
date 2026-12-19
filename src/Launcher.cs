using System;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Linq;
using System.Net;
using System.Text;
using System.Threading;
using System.Threading.Tasks;
using System.Windows.Forms;

[assembly: System.Reflection.AssemblyTitle("Vampire Party Expanded Launcher")]
[assembly: System.Reflection.AssemblyProduct("Vampire Party Expanded")]

namespace PartyExpanded
{
    // Steam passes the original executable and its arguments through %command%.
    // A standalone launch goes through Steam so ownership and invitations work.
    internal static class Launch
    {
        internal static string Quote(string arg)
        {
            var result = new StringBuilder("\"");
            int slashes = 0;
            foreach (char c in arg)
            {
                if (c == '\\') { ++slashes; continue; }
                if (c == '"') result.Append('\\', slashes + 1);
                result.Append('\\', slashes).Append(c);
                slashes = 0;
            }
            return result.Append('\\', slashes * 2).Append('"').ToString();
        }

        internal static ProcessStartInfo Game(string directory, string[] args)
        {
            if (args.Length == 0)
                return new ProcessStartInfo("steam://rungameid/5711280") { UseShellExecute = true };
            string game = Path.Combine(directory, "VampireParty.exe");
            if (args.Length < 2 || args[0] != "--steam" ||
                !String.Equals(Path.GetFullPath(args[1]), game, StringComparison.OrdinalIgnoreCase))
                throw new ArgumentException("Check the Steam launch options. The launcher must be beside VampireParty.exe.");
            return new ProcessStartInfo(game, String.Join(" ", args.Skip(2).Select(Quote)))
                { WorkingDirectory = directory, UseShellExecute = false };
        }

        [STAThread]
        static int Main(string[] args)
        {
            ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            try
            {
                string folder = Path.GetDirectoryName(Application.ExecutablePath);
                if (!File.Exists(Path.Combine(folder, "VampireParty.exe")))
                    throw new FileNotFoundException("Copy PartyExpandedLauncher.exe beside VampireParty.exe to use it.");
                var start = Game(folder, args);
                using (var window = new Launcher(folder, start))
                {
                    window.Shown += async (s, e) => await window.CheckAsync(!start.UseShellExecute);
                    Application.Run(window);
                    // Steam should keep tracking this session until the actual game exits.
                    using (var child = window.Child)
                        if (child != null && !start.UseShellExecute) child.WaitForExit();
                }
                return 0;
            }
            catch (Exception e)
            {
                MessageBox.Show(e.Message, "Vampire Party Expanded", MessageBoxButtons.OK, MessageBoxIcon.Warning);
                return 1;
            }
        }
    }

    internal sealed class Launcher : Form
    {
        readonly string folder;
        readonly ProcessStartInfo game;
        readonly CancellationTokenSource stop = new CancellationTokenSource();
        readonly Label headline, details, installed;
        readonly Button update, play;
        readonly LinkLabel retry, notes, steam;
        UpdateRelease latest;
        internal Process Child { get; private set; }

        static readonly Color Ink = Color.FromArgb(29, 24, 39);
        static readonly Color Muted = Color.FromArgb(205, 198, 218);
        static readonly Color Gold = Color.FromArgb(255, 206, 117);

        internal Launcher(string directory, ProcessStartInfo start)
        {
            folder = directory;
            game = start;
            Text = "Vampire Party Expanded";
            FormBorderStyle = FormBorderStyle.FixedSingle;
            MaximizeBox = false;
            ShowIcon = false;
            StartPosition = FormStartPosition.CenterScreen;
            AutoScaleMode = AutoScaleMode.Dpi;
            AutoScaleDimensions = new SizeF(96, 96);
            ClientSize = new Size(506, 295);
            BackColor = Ink;
            Font = new Font("Segoe UI", 10);
            Controls.Add(new Panel { BackColor = Color.FromArgb(224, 52, 86), Dock = DockStyle.Top, Height = 4 });
            Line("VAMPIRE PARTY EXPANDED", 24, 24, 252, 22, 10, FontStyle.Bold, Gold);
            installed = Line("", 272, 24, 209, 22, 10, FontStyle.Regular, Muted);
            installed.TextAlign = ContentAlignment.TopRight;
            headline = Line("Checking GitHub…", 22, 64, 465, 40, 18, FontStyle.Bold, Color.White);
            details = Line("Play now to skip this check.", 24, 109, 458, 59, 10.5f, FontStyle.Regular, Muted);
            retry = Link("Check again", 24, 111);
            retry.Click += async (s, e) => await CheckAsync(false);
            notes = Link("Release notes", 153, 130);
            notes.Click += (s, e) => {
                try { Process.Start(latest.PageUrl); }
                catch { MessageBox.Show(this, latest.PageUrl, "Open release notes"); }
            };
            steam = Link("Use with Steam", 358, 125);
            steam.TextAlign = ContentAlignment.MiddleRight;
            steam.Visible = start.UseShellExecute;
            steam.Click += (s, e) => {
                string option = Launch.Quote(Application.ExecutablePath) + " --steam %command%";
                if (MessageBox.Show(this, "Check before each Steam launch? Copy the line below into Vampire Party → " +
                    "Properties → General → Launch Options. Keep any existing game arguments after %command%.\n\n" +
                    option + "\n\nCopy this line to the clipboard?", Text, MessageBoxButtons.YesNo) == DialogResult.Yes)
                {
                    try { Clipboard.SetText(option); }
                    catch { MessageBox.Show(this, "Could not copy the line. Try again.", Text); }
                }
            };
            play = ActionButton("Play now", 24, 213, false);
            play.Click += (s, e) => Play();
            update = ActionButton("Update and play", 249, 232, true);
            update.Click += async (s, e) => await InstallAsync();
            retry.Enabled = notes.Visible = false;
            OfferUpdate(false);
            FormClosed += (s, e) => stop.Cancel();
        }

        void OfferUpdate(bool available)
        {
            update.Enabled = update.Visible = available;
            play.Width = (available ? update.Left : update.Right) - play.Left - (available ? 12 : 0);
            play.BackColor = available ? Color.FromArgb(66, 57, 82) : Color.FromArgb(184, 31, 72);
        }

        Label Line(string text, int x, int y, int width, int height, float size, FontStyle style, Color color)
        {
            var label = new Label { Text = text, Bounds = new Rectangle(x, y, width, height),
                ForeColor = color, Font = new Font("Segoe UI", size, style) };
            Controls.Add(label);
            return label;
        }

        LinkLabel Link(string text, int x, int width)
        {
            var link = new LinkLabel { Text = text, Bounds = new Rectangle(x, 167, width, 25),
                LinkColor = Gold, ActiveLinkColor = Color.White, TextAlign = ContentAlignment.MiddleLeft };
            Controls.Add(link);
            return link;
        }

        Button ActionButton(string text, int x, int width, bool primary)
        {
            var button = new Button { Text = text, Bounds = new Rectangle(x, 223, width, 46),
                FlatStyle = FlatStyle.Flat, ForeColor = Color.White, Font = new Font("Segoe UI", 11, FontStyle.Bold) };
            button.FlatAppearance.BorderSize = 0;
            button.EnabledChanged += (s, e) => button.BackColor = button.Enabled && primary
                ? Color.FromArgb(184, 31, 72) : Color.FromArgb(66, 57, 82);
            button.BackColor = Color.FromArgb(66, 57, 82);
            Controls.Add(button);
            return button;
        }

        void Play()
        {
            try
            {
                Child = Process.Start(game);
                Close();
            }
            catch (Exception e) { MessageBox.Show(this, e.Message, "Could not start Vampire Party"); }
        }

        internal void ShowRelease(Version current, UpdateRelease release)
        {
            latest = release;
            notes.Visible = release != null;
            installed.Text = current == null ? "Version unknown" : "Installed  v" + current.ToString(3);
            bool newer = current != null && release != null && release.Version > current;
            OfferUpdate(newer && release.CanInstall);
            if (current == null)
            {
                headline.Text = "Check your installation";
                details.Text = "Install PartyExpanded.asi from version 1.1.2 or later beside this launcher to enable updates.";
            }
            else if (release == null)
            {
                headline.Text = "Couldn’t check GitHub";
                details.Text = "You can play with your installed version or try again.";
            }
            else if (!newer)
            {
                headline.Text = "Ready to play";
                details.Text = "Latest GitHub release  " + release.Tag + ".  Your mod is up to date.";
            }
            else
            {
                headline.Text = "Version " + release.Version.ToString(3) + " is available";
                details.Text = release.CanInstall
                    ? "Update only the mod and keep a backup. Your settings, loader and custom media stay in place."
                    : "Open the release notes to update manually. A verified Windows package is unavailable.";
            }
        }

        internal async Task CheckAsync(bool autoPlay)
        {
            retry.Enabled = notes.Visible = false;
            OfferUpdate(false);
            headline.Text = "Checking GitHub…";
            details.Text = "Play now to skip this check.";
            Version current = null;
            UpdateRelease release = null;
            try
            {
                current = UpdateInstall.InstalledVersion(folder);
                if (current != null)
                {
                    installed.Text = "Installed  v" + current.ToString(3);
                    release = await UpdateFeed.LatestAsync(stop.Token);
                }
            }
            catch (Exception) { /* Launching offline is supported. */ }
            if (stop.IsCancellationRequested) return;
            ShowRelease(current, release);
            retry.Enabled = true;
            if (autoPlay && (release == null || release.Version <= current)) Play();
        }

        async Task InstallAsync()
        {
            if (latest == null || !update.Enabled) return;
            retry.Enabled = play.Enabled = update.Enabled = false;
            headline.Text = "Updating to " + latest.Tag + "…";
            details.Text = "Downloading and verifying the release before replacing the plugin.";
            try
            {
                var data = await UpdateFeed.DownloadAsync(latest, stop.Token);
                if (stop.IsCancellationRequested) return;
                UpdateInstall.Apply(folder, data, latest.Sha256, latest.Version);
                ShowRelease(latest.Version, latest);
                Play();
            }
            catch (Exception e)
            {
                if (stop.IsCancellationRequested) return;
                headline.Text = "Update stopped";
                details.Text = "Check the game folder or try again. You can still choose Play now.";
                MessageBox.Show(this, e.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning);
            }
            finally
            {
                if (!stop.IsCancellationRequested) retry.Enabled = play.Enabled = true;
            }
        }
    }
}
