using System;
using System.IO;
using System.Text;
using System.Threading;

namespace PartyExpanded
{
    internal static class UpdateFeedTests
    {
        private static void Check(bool success, string reason)
        {
            if (!success) throw new Exception("Release feed test failed: " + reason);
        }

        private static UpdateRelease Read(string json)
        {
            return UpdateFeed.Parse(Encoding.UTF8.GetBytes(json));
        }

        public static void Run()
        {
            var digest = new string('b', 64);
            const string name = "Vampire-Party-Expanded-v1.1.10-win64.zip";
            const string releases = "https://github.com/test-owner/Vampire-Party-Expanded/releases";
            const string page = releases + "/tag/v1.1.10";
            var url = releases + "/download/v1.1.10/" + name;
            var asset = "{\"name\":\"" + name + "\",\"browser_download_url\":\"" + url +
                "\",\"state\":\"uploaded\",\"size\":2222,\"digest\":\"sha256:" + digest + "\"}";
            var json = "{\"tag_name\":\"v1.1.10\",\"draft\":false,\"prerelease\":false," +
                "\"html_url\":\"" + page + "\",\"assets\":[{\"name\":\"other\"}," + asset + "]}";
            var latest = Read(json);
            Check(latest.CanInstall && latest.Tag == "v1.1.10" && latest.Sha256 == digest &&
                  latest.Version == new Version(1,1,10,0) && latest.Version > new Version(1,1,9,0) &&
                  latest.DownloadUrl == url && latest.PageUrl == page,
                  "numeric versions and official links");
            Check(Read(json.Replace("v1.1.10", "1.1.10").Replace("Expanded-1", "Expanded-v1")).CanInstall,
                  "unprefixed release tags");
            Check(Read(json.Replace("test-owner", "test2")).CanInstall, "valid GitHub owner change");

            foreach (var bad in new[] {
                json.Replace("v1.1.10", "v1.1.10-rc.1"), json.Replace("v1.1.10", "v1.1.65536"),
                json.Replace("v1.1.10", "v01.1.10"), json.Replace("v1.1.10", "v1.1.10/other"),
                json.Replace("https://", "http://"), json.Replace("github.com", "github.com.example"),
                json.Replace("test-owner","-owner"), json.Replace("test-owner",".."),
                json.Replace("test-owner","another/project"), json.Replace("test-owner", new string('x', 40)),
                json.Replace(page, page + "?query"), json.Replace(page, releases + "/tag/v1.1.11"),
                json.Replace("Vampire-Party-Expanded/releases","another-project/releases"),
                json.Replace("draft\":false","draft\":true"), json.Replace("prerelease\":false","prerelease\":true") })
            {
                try { Read(bad); throw new Exception("Accepted invalid or unstable release."); }
                catch (InvalidDataException) {}
            }
            foreach (var manual in new[] {
                json.Replace("," + asset, ""), json.Replace(asset, asset + "," + asset),
                json.Replace("sha256:", ""), json.Replace(digest, new string('z',64)),
                json.Replace("2222","0"), json.Replace("2222","99999999"),
                json.Replace("uploaded","starter"), json.Replace(name,"source.zip"),
                json.Replace(url, "https://invalid.example/" + name) })
            {
                var release = Read(manual);
                Check(!release.CanInstall && release.PageUrl == latest.PageUrl, "manual release fallback");
                try
                {
                    UpdateFeed.DownloadAsync(release, new CancellationToken(true)).GetAwaiter().GetResult();
                    throw new Exception("Unverified download allowed.");
                }
                catch (InvalidOperationException) {}
            }

            const string host = "release-assets.githubusercontent.com";
            Check(UpdateFeed.IsAssetRedirect(new Uri("https://" + host + "/asset?token=test")), "asset redirect");
            foreach (var location in new[] { "https://" + host + ".example/", "http://" + host + "/",
                "https://user@" + host + "/", "https://" + host + ":444/", "https://github.com/" })
                Check(!UpdateFeed.IsAssetRedirect(new Uri(location)), "blocked redirect");
            Check(!UpdateFeed.IsAssetRedirect(null) && !UpdateFeed.IsAssetRedirect(new Uri("/asset", UriKind.Relative)),
                  "missing or relative redirect");
        }
    }
}
