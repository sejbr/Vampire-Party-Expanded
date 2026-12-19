using System;
using System.IO;
using System.Net;
using System.Net.Http;
using System.Runtime.Serialization;
using System.Runtime.Serialization.Json;
using System.Text.RegularExpressions;
using System.Threading;
using System.Threading.Tasks;

namespace PartyExpanded
{
    internal sealed class UpdateRelease
    {
        public Version Version { get; private set; }
        public string Tag { get; private set; }
        public string Sha256 { get; private set; }
        public bool CanInstall { get { return Sha256 != null; } }
        private readonly string releases;
        public string PageUrl { get { return releases + "/tag/" + Tag; } }
        internal int Size { get; private set; }
        internal string DownloadUrl
        {
            get { return releases + "/download/" + Tag + "/" + UpdateFeed.FileName(Version); }
        }

        internal UpdateRelease(Version version, string tag, string releases, string hash = null, int size = 0)
        {
            Version = version;
            Tag = tag;
            this.releases = releases;
            Sha256 = hash;
            Size = size;
        }
    }

    internal static class UpdateFeed
    {
        // Pin the project by its GitHub repository ID, even if its owner changes.
        private const string Latest = "https://api.github.com/repositories/1503261115/releases/latest";
        private const int MaxMetadata = 1024 * 1024;
        private const int MaxArchive = 32 * 1024 * 1024;

        [DataContract]
        private sealed class Release
        {
            [DataMember(IsRequired = true)] public string tag_name { get; set; }
            [DataMember(IsRequired = true)] public string html_url { get; set; }
            [DataMember(IsRequired = true)] public bool draft { get; set; }
            [DataMember(IsRequired = true)] public bool prerelease { get; set; }
            [DataMember] public Asset[] assets { get; set; }
        }

        [DataContract]
        private sealed class Asset
        {
            [DataMember] public string name { get; set; }
            [DataMember] public string state { get; set; }
            [DataMember] public string browser_download_url { get; set; }
            [DataMember] public long size { get; set; }
            [DataMember] public string digest { get; set; }
        }

        internal static string FileName(Version version)
        {
            return "Vampire-Party-Expanded-v" + version.ToString(3) + "-win64.zip";
        }

        internal static UpdateRelease Parse(byte[] metadata)
        {
            Release release;
            using (var stream = new MemoryStream(metadata, false))
                release = (Release)new DataContractJsonSerializer(typeof(Release)).ReadObject(stream);
            if (release == null || release.draft || release.prerelease ||
                !Regex.IsMatch(release.tag_name ?? "", @"\Av?[0-9]{1,5}\.[0-9]{1,5}\.[0-9]{1,5}\z"))
                throw new InvalidDataException("Expected a stable GitHub release.");

            var number = release.tag_name.TrimStart('v');
            var version = new Version(number + ".0");
            if (version.ToString(3) != number || version.Major > 65535 ||
                version.Minor > 65535 || version.Build > 65535)
                throw new InvalidDataException("Invalid release version.");

            // Only accept the canonical project and tag on github.com. GitHub supplies the
            // current owner through the pinned API endpoint, which never follows redirects.
            var page = Regex.Match(release.html_url ?? "",
                @"\A(https://github\.com/[a-zA-Z0-9](?:[a-zA-Z0-9-]{0,37}[a-zA-Z0-9])?" +
                @"/Vampire-Party-Expanded/releases)/tag/" + Regex.Escape(release.tag_name) + @"\z");
            if (!page.Success) throw new InvalidDataException("Invalid GitHub release page.");
            string releases = page.Groups[1].Value;
            // A valid tag without a matching, verifiable package still has a release page.
            var manual = new UpdateRelease(version, release.tag_name, releases);
            Asset match = null;
            foreach (var asset in release.assets ?? new Asset[0])
            {
                if (asset == null || asset.name != FileName(version)) continue;
                if (match != null) return manual;
                match = asset;
            }
            if (match == null || match.state != "uploaded" || match.browser_download_url != manual.DownloadUrl ||
                match.size <= 0 || match.size > MaxArchive ||
                !Regex.IsMatch(match.digest ?? "", @"\Asha256:[0-9a-fA-F]{64}\z")) return manual;
            return new UpdateRelease(version, release.tag_name, releases, match.digest.Substring(7), (int)match.size);
        }

        public static async Task<UpdateRelease> LatestAsync(CancellationToken token)
        {
            return Parse(await FetchAsync(null, token).ConfigureAwait(false));
        }

        public static async Task<byte[]> DownloadAsync(UpdateRelease release, CancellationToken token)
        {
            if (release == null || !release.CanInstall)
                throw new InvalidOperationException("No verified release package is available.");
            return await FetchAsync(release, token).ConfigureAwait(false);
        }

        internal static bool IsAssetRedirect(Uri uri)
        {
            return uri != null && uri.IsAbsoluteUri && uri.Scheme == Uri.UriSchemeHttps && uri.IsDefaultPort &&
                uri.UserInfo.Length == 0 && uri.Fragment.Length == 0 &&
                (uri.Host == "release-assets.githubusercontent.com" || uri.Host == "objects.githubusercontent.com" ||
                 uri.Host == "github-releases.githubusercontent.com");
        }

        private static async Task<byte[]> FetchAsync(UpdateRelease release, CancellationToken token)
        {
            bool metadata = release == null;
            var uri = new Uri(metadata ? Latest : release.DownloadUrl);
            int limit = metadata ? MaxMetadata : release.Size;
            using (var timeout = CancellationTokenSource.CreateLinkedTokenSource(token))
            using (var client = new HttpClient(new HttpClientHandler { AllowAutoRedirect = false, UseCookies = false }))
            {
                timeout.CancelAfter(TimeSpan.FromSeconds(metadata ? 5 : 40));
                client.DefaultRequestHeaders.UserAgent.ParseAdd("Vampire-Party-Expanded");
                client.DefaultRequestHeaders.Accept.ParseAdd(metadata ? "application/vnd.github+json" : "application/octet-stream");
                for (int redirects = 0; ; ++redirects)
                {
                    using (var response = await client.GetAsync(uri, HttpCompletionOption.ResponseHeadersRead,
                                                               timeout.Token).ConfigureAwait(false))
                    {
                        int status = (int)response.StatusCode;
                        if (!metadata && redirects < 3 && (status == 301 || status == 302 || status == 303 ||
                            status == 307 || status == 308) && IsAssetRedirect(response.Headers.Location))
                        {
                            uri = response.Headers.Location;
                            continue;
                        }
                        response.EnsureSuccessStatusCode();
                        if (response.StatusCode != HttpStatusCode.OK || response.Content.Headers.ContentLength > limit)
                            throw new InvalidDataException("Unexpected release response or size.");

                        // On .NET Framework a pending stream read may ignore its cancellation token.
                        using (timeout.Token.Register(response.Dispose))
                        using (var input = await response.Content.ReadAsStreamAsync().ConfigureAwait(false))
                        using (var data = new MemoryStream())
                        {
                            var buffer = new byte[32768];
                            int count;
                            while ((count = await input.ReadAsync(buffer, 0, buffer.Length, timeout.Token)
                                                       .ConfigureAwait(false)) != 0)
                            {
                                if (data.Length + count > limit) throw new InvalidDataException("Release data is too large.");
                                data.Write(buffer, 0, count);
                            }
                            timeout.Token.ThrowIfCancellationRequested();
                            if (!metadata && data.Length != limit) throw new InvalidDataException("Incomplete release package.");
                            return data.ToArray();
                        }
                    }
                }
            }
        }
    }
}
