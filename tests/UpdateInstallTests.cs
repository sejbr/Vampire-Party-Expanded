using System;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Security.Cryptography;

namespace PartyExpanded
{
    internal static class UpdateInstallTests
    {
        const string Plugin = "PartyExpanded.asi";

        static void Check(bool success)
        {
            if (!success) throw new Exception("Unexpected update installation result.");
        }

        static string Hash(byte[] bytes)
        {
            using (var sha = SHA256.Create())
                return BitConverter.ToString(sha.ComputeHash(bytes)).Replace("-", "").ToLowerInvariant();
        }

        static byte[] Package(byte[] bytes, params string[] names)
        {
            using (var output = new MemoryStream())
            {
                using (var zip = new ZipArchive(output, ZipArchiveMode.Create, true))
                    foreach (var name in names)
                        using (var file = zip.CreateEntry(name).Open())
                            file.Write(bytes, 0, bytes.Length);
                return output.ToArray();
            }
        }

        static void Reject(string folder, byte[] zip, Version target, string digest = null)
        {
            string path = Path.Combine(folder, Plugin);
            byte[] original = File.ReadAllBytes(path);
            try { UpdateInstall.Apply(folder, zip, digest ?? Hash(zip), target); }
            catch (InvalidDataException)
            {
                Check(original.SequenceEqual(File.ReadAllBytes(path)));
                return;
            }
            throw new Exception("Accepted a bad or outdated plugin.");
        }

        public static void Run()
        {
            string folder = Path.Combine(Path.GetTempPath(), "PartyExpanded-" + Guid.NewGuid().ToString("N"));
            string path = Path.Combine(folder, Plugin);
            string game = Path.Combine(folder, "VampireParty.exe");
            string[] preserved = { "version.dll", "PartyExpanded.ini", "PartyExpanded-Haru.wav", "PartyExpanded-Haru.png" };
            byte[] plugin = File.ReadAllBytes(Path.Combine("build", Plugin));
            Directory.CreateDirectory(folder);
            try
            {
                Check(UpdateInstall.InstalledVersion(folder) == null);
                File.WriteAllText(game, "game");
                foreach (string name in preserved) File.WriteAllText(Path.Combine(folder, name), "untouched");
                File.WriteAllBytes(path, plugin);
                Version target = UpdateInstall.InstalledVersion(folder);
                Check(target != null);

                // Change only VS_FIXEDFILEINFO.dwFileVersionMS/LS in our disposable copy.
                byte[] older = (byte[])plugin.Clone();
                int start = Enumerable.Range(0, older.Length - 16).Single(i =>
                    BitConverter.ToUInt32(older, i) == 0xfeef04bd && BitConverter.ToUInt32(older, i + 4) == 0x10000);
                Array.Clear(older, start + 8, 8);
                older[start + 8] = 1;
                File.WriteAllBytes(path, older);
                Check(UpdateInstall.InstalledVersion(folder) == new Version(0, 1, 0, 0));

                byte[] zip = Package(plugin, Plugin, "version.dll", "PartyExpanded.ini", "PartyExpanded-Haru.wav", "PartyExpanded-Haru.png");
                Reject(folder, zip, target, new string('0', 64));
                Reject(folder, Package(plugin, "../" + Plugin), target);
                Reject(folder, Package(plugin, Plugin, Plugin), target);
                Reject(folder, Package(plugin, Plugin, "other/" + Plugin), target);
                Reject(folder, Package(new byte[256], Plugin), target);
                Reject(folder, Package(new byte[16 * 1024 * 1024 + 1], Plugin), target);
                Reject(folder, Package(older, Plugin), target);
                Check(!File.Exists(path + ".bak"));
                try
                {
                    UpdateInstall.ApplyIfClosed(folder, zip, Hash(zip), target, () => true);
                    throw new Exception("Allowed an update in a running game.");
                }
                catch (IOException) { }
                Check(!File.Exists(path + ".bak") && older.SequenceEqual(File.ReadAllBytes(path)));
                File.WriteAllText(path + ".bak", "previous backup");
                using (File.OpenRead(path))
                {
                    try
                    {
                        UpdateInstall.ApplyIfClosed(folder, zip, Hash(zip), target, () => false);
                        throw new Exception("Replaced a locked plugin.");
                    }
                    catch (IOException) { }
                }
                Check(older.SequenceEqual(File.ReadAllBytes(path)));
                Check(File.ReadAllText(path + ".bak") == "previous backup");
                UpdateInstall.ApplyIfClosed(folder, zip, Hash(zip), target, () => false);
                Check(plugin.SequenceEqual(File.ReadAllBytes(path)));
                Check(older.SequenceEqual(File.ReadAllBytes(path + ".bak")));
                Reject(folder, zip, target);
                Reject(folder, Package(older, Plugin), new Version(0, 1, 0, 0));
                Check(File.ReadAllText(game) == "game");
                foreach (string name in preserved) Check(File.ReadAllText(Path.Combine(folder, name)) == "untouched");
                Check(Directory.GetFiles(folder).Length == preserved.Length + 3);
                Console.WriteLine("Update integrity, archive boundaries, version checks, replacement and backup passed.");
            }
            finally
            {
                foreach (string name in preserved) File.Delete(Path.Combine(folder, name));
                File.Delete(path);
                File.Delete(path + ".bak");
                File.Delete(game);
                Directory.Delete(folder);
            }
        }
    }
}
