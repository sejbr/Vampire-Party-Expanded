using System;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Security.Cryptography;

namespace PartyExpanded
{
    internal static class UpdateInstall
    {
        const string Plugin = "PartyExpanded.asi";
        const int MaxArchive = 32 * 1024 * 1024;
        const int MaxPlugin = 16 * 1024 * 1024;

        static string GameFolder(string directory)
        {
            var folder = new DirectoryInfo(directory);
            for (var current = folder; current != null; current = current.Parent)
                if ((File.GetAttributes(current.FullName) & FileAttributes.ReparsePoint) != 0)
                    throw new IOException("Please use the real game directory instead of a linked folder.");
            return folder.FullName;
        }

        static bool RegularFile(string path)
        {
            FileAttributes attributes;
            try { attributes = File.GetAttributes(path); }
            catch (FileNotFoundException) { return false; }
            if ((attributes & (FileAttributes.Directory | FileAttributes.ReparsePoint)) != 0)
                throw new IOException("Expected an ordinary file for " + Path.GetFileName(path) + ".");
            return true;
        }

        static Version PluginVersion(string path)
        {
            if (!RegularFile(path)) return null;
            var info = FileVersionInfo.GetVersionInfo(path);
            if (info.ProductName != "Vampire Party Expanded" || info.OriginalFilename != Plugin ||
                String.IsNullOrEmpty(info.FileVersion)) return null;
            return new Version(info.FileMajorPart, info.FileMinorPart, info.FileBuildPart, info.FilePrivatePart);
        }

        public static Version InstalledVersion(string directory)
        {
            return PluginVersion(Path.Combine(GameFolder(directory), Plugin));
        }

        static byte[] ReadPlugin(byte[] archive, string sha256)
        {
            if (archive == null || archive.Length == 0 || archive.Length > MaxArchive)
                throw new InvalidDataException("Unexpected release archive size.");
            using (var hash = SHA256.Create())
            {
                string digest = BitConverter.ToString(hash.ComputeHash(archive)).Replace("-", "");
                if (!String.Equals(digest, sha256, StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("The download failed the GitHub SHA-256 check.");
            }

            // Never use an archive member's name as a filesystem path.
            using (var zip = new ZipArchive(new MemoryStream(archive, false), ZipArchiveMode.Read))
            {
                if (zip.Entries.Count > 64) throw new InvalidDataException("Unexpected release contents.");
                ZipArchiveEntry plugin = null;
                foreach (var entry in zip.Entries)
                {
                    if (!String.Equals(Path.GetFileName(entry.FullName), Plugin, StringComparison.OrdinalIgnoreCase))
                        continue;
                    if (entry.FullName != Plugin || plugin != null)
                        throw new InvalidDataException("Ambiguous plugin in release archive.");
                    plugin = entry;
                }
                if (plugin == null || plugin.Length < 64 || plugin.Length > MaxPlugin)
                    throw new InvalidDataException("Missing or incorrectly sized plugin.");
                using (var input = new BinaryReader(plugin.Open()))
                {
                    byte[] data = input.ReadBytes((int)plugin.Length);
                    if (data.Length != plugin.Length || input.BaseStream.ReadByte() != -1)
                        throw new InvalidDataException("Incorrect uncompressed plugin size.");
                    int pe = BitConverter.ToInt32(data, 0x3c);
                    if (BitConverter.ToUInt16(data, 0) != 0x5a4d || pe < 64 || pe > data.Length - 26 ||
                        BitConverter.ToUInt32(data, pe) != 0x4550 || BitConverter.ToUInt16(data, pe + 4) != 0x8664 ||
                        (BitConverter.ToUInt16(data, pe + 22) & 0x2002) != 0x2002 ||
                        BitConverter.ToUInt16(data, pe + 24) != 0x20b)
                        throw new InvalidDataException("The plugin is not a Windows x64 DLL.");
                    return data;
                }
            }
        }

        public static void Apply(string directory, byte[] archive, string sha256, Version expectedVersion)
        {
            ApplyIfClosed(directory, archive, sha256, expectedVersion, GameRunning);
        }

        static bool GameRunning()
        {
            var games = Process.GetProcessesByName("VampireParty");
            foreach (var game in games) game.Dispose();
            return games.Length != 0;
        }

        internal static void ApplyIfClosed(string directory, byte[] archive, string sha256, Version expectedVersion,
                                           Func<bool> gameRunning)
        {
            string folder = GameFolder(directory);
            if (!RegularFile(Path.Combine(folder, "VampireParty.exe")))
                throw new IOException("The game executable is missing.");
            string installed = Path.Combine(folder, Plugin);
            string backup = installed + ".bak";
            RegularFile(backup);
            Version current = PluginVersion(installed);
            if (current == null || expectedVersion == null || expectedVersion <= current)
                throw new InvalidDataException("Updating requires a recognized installation and a newer release.");

            byte[] data = ReadPlugin(archive, sha256);
            string staged = Path.Combine(folder, Path.GetRandomFileName());
            bool created = false;
            try
            {
                using (var file = new FileStream(staged, FileMode.CreateNew, FileAccess.Write, FileShare.None))
                {
                    created = true;
                    file.Write(data, 0, data.Length);
                    file.Flush(true);
                }
                if (PluginVersion(staged) != expectedVersion)
                    throw new InvalidDataException("The plugin identity or version differs from the release.");
                if (gameRunning()) throw new IOException("Close Vampire Party before updating.");
                if (PluginVersion(installed) != current)
                    throw new IOException("The installed plugin changed during the update.");
                // Same-volume replacement keeps the old plugin as a rollback copy.
                File.Replace(staged, installed, backup);
                created = false;
            }
            finally
            {
                if (created) File.Delete(staged);
            }
        }
    }
}
