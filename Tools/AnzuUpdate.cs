using System;
using System.IO;
using System.IO.Compression;
using System.Net;
using System.Linq;
using System.Text;
using System.Diagnostics;
using System.Threading;
using System.Security.Cryptography;
using System.Web.Script.Serialization;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System.Collections.Generic;

internal static class AnzuUpdater
{
    public class Entry
    {
        public string path, old, sha;
        public long size;
    }
    public class Patch
    {
        public int format;
        public string source, target, sha;
        public long size;
        public Entry[] files;
    }

    const string Repo = "leonard463/anzuUe5";
    const string Work = ".AnzuUpdate";
    const string Journal = Work + "/install.sig";
    const string VersionFile = "AnzuVersion.txt";
    const string Self = "AnzuUpdate.exe";
    const string Launcher = "AnzuUE5.exe";
    static readonly JavaScriptSerializer Json = new JavaScriptSerializer();
    static readonly byte[] Buffer = new byte[262144];
    static Process Game;
    static bool Installing;
    static string LastStatus = "";

    static void Status(string text)
    {
        if (text == LastStatus) return;
        LastStatus = text;
        Console.WriteLine(text);
        Console.Out.Flush();
    }

    static void Check(bool ok)
    {
        if (!ok) throw new InvalidDataException("文件校验失败");
    }

    static Version Parse(string version)
    {
        Check(Regex.IsMatch(version, @"^\d{1,8}\.\d{1,8}\.\d{1,8}$"));
        return Version.Parse(version);
    }

    static string Hash(string file)
    {
        using (var fp = File.OpenRead(file))
        using (var sha = SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(fp)).Replace("-", "").ToLowerInvariant();
    }

    static void SafePath(string path)
    {
        Check(Regex.IsMatch(path, @"^[a-zA-Z0-9_.\-/]+$"));
        string current = ".";
        foreach (var part in path.Split('/'))
        {
            Check(part.Length > 0 && !part.EndsWith(".") && !part.Equals("Saved", StringComparison.OrdinalIgnoreCase));
            current = Path.Combine(current, part);
            if (File.Exists(current) || Directory.Exists(current))
                Check((File.GetAttributes(current) & FileAttributes.ReparsePoint) == 0);
        }
    }

    static Patch Authenticate(string envelope)
    {
        var lines = envelope.Trim().Split('\n');
        Check(lines.Length == 2);
        byte[] raw = Convert.FromBase64String(lines[1]);
        using (var rsa = new RSACryptoServiceProvider())
        using (var input = typeof(AnzuUpdater).Assembly.GetManifestResourceStream("AnzuPublic"))
        using (var reader = new StreamReader(input))
        {
            rsa.ImportParameters(new RSAParameters { Modulus = Convert.FromBase64String(reader.ReadToEnd()), Exponent = new byte[]{1,0,1} });
            Check(rsa.VerifyData(raw, "SHA256", Convert.FromBase64String(lines[0])));
        }
        var patch = Json.Deserialize<Patch>(Encoding.UTF8.GetString(raw));
        Check(patch.format == 1 && Parse(patch.target) > Parse(patch.source) && patch.size > 0 && patch.size < 2147483648L);
        var names = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
        foreach (var f in patch.files)
        {
            SafePath(f.path);
            Check(names.Add(f.path) && f.size >= 0);
            Check(f.path == Launcher || f.path == Self || f.path == VersionFile ||
                f.path == "NOTICES.txt" || f.path == "VehicleAudio.txt" || f.path == "GSI.txt" || f.path == "ShinkuReadme.txt" ||
                f.path.StartsWith("AnzuUE5/Binaries/") || f.path.StartsWith("AnzuUE5/Content/Paks/") ||
                f.path.StartsWith("AnzuUE5/Plugins/") || f.path.StartsWith("Engine/"));
        }
        Check(names.Contains(Launcher) && names.Contains(Self) && names.Contains(VersionFile));
        return patch;
    }

    static void Fetch(string url, Stream output, long limit, bool progress)
    {
        var request = (HttpWebRequest)WebRequest.Create(url);
        request.UserAgent = "AnzuUE5-Updater";
        request.Timeout = 30000;
        request.ReadWriteTimeout = 45000;
        using (var response = (HttpWebResponse)request.GetResponse())
        using (var stream = response.GetResponseStream())
        {
            Check(response.ResponseUri.Scheme == "https" && response.StatusCode == HttpStatusCode.OK);
            long done = 0;
            int count;
            while ((count = stream.Read(Buffer, 0, Buffer.Length)) > 0)
            {
                done += count;
                Check(done <= limit);
                output.Write(Buffer, 0, count);
                if (progress) Status("download " + (100 * done / limit));
            }
            if (progress) Check(done == limit);
        }
    }

    static string Text(string url)
    {
        using (var data = new MemoryStream())
        {
            Fetch(url, data, 1048576, false);
            return Encoding.UTF8.GetString(data.ToArray());
        }
    }

    static void Copy(Stream input, Stream output, int length)
    {
        while (length > 0)
        {
            int n = input.Read(Buffer, 0, length);
            Check(n > 0);
            output.Write(Buffer, 0, n);
            length -= n;
        }
    }

    static string Temp(Entry f, string suffix)
    {
        return Work + "/" + f.path.Replace("/", "+") + suffix;
    }

    static void BuildFiles(Patch patch)
    {
        long total = patch.files.Sum(f => f.size), done = 0;
        using (var fp = File.OpenRead(Work + "/data"))
        using (var gzip = new GZipStream(fp, CompressionMode.Decompress))
        using (var reader = new BinaryReader(gzip))
        {
            foreach (var f in patch.files)
            {
                bool exists = File.Exists(f.path);
                if (f.old != null) Check(exists && Hash(f.path) == f.old);
                else Check(!exists || (patch.source == "0.0.3" && f.path == Self));
                if (f.sha != null && f.sha != f.old)
                {
                    string staged = Temp(f, ".new");
                    using (var dst = new FileStream(staged, FileMode.CreateNew, FileAccess.Write))
                    using (var src = f.old == null ? null : File.OpenRead(f.path))
                    {
                        while (dst.Position < f.size)
                        {
                            long offset = reader.ReadInt64();
                            int n = reader.ReadInt32();
                            Check(n > 0 && n <= Buffer.Length && n <= f.size - dst.Position);
                            if (offset == -1) Copy(gzip, dst, n);
                            else
                            {
                                Check(src != null && offset >= 0 && offset <= src.Length - n);
                                src.Position = offset;
                                Copy(src, dst, n);
                            }
                            Status("verify " + (100 * (done + dst.Position) / total));
                        }
                        dst.Flush(true);
                    }
                    Check(Hash(staged) == f.sha);
                }
                done += f.size;
            }
            Check(gzip.ReadByte() == -1);
        }
    }

    static void Move(string from, string to)
    {
        for (int i = 0; ; i++)
        {
            try { File.Move(from, to); return; }
            catch (IOException) { if (i >= 40) throw; Thread.Sleep(125); }
        }
    }

    static void Rollback(Patch patch)
    {
        foreach (var f in patch.files.Reverse())
        {
            string backup = Temp(f, ".old");
            if (File.Exists(backup))
            {
                if (File.Exists(f.path)) Move(f.path, Temp(f, ".new"));
                Move(backup, f.path);
            }
            else if (f.old == null && !File.Exists(Temp(f, ".new")) && File.Exists(f.path) && Hash(f.path) == f.sha)
                Move(f.path, Temp(f, ".new"));
        }
        File.Delete(Journal);
    }

    static void Apply(Patch patch)
    {
        File.Move(Work + "/checked.sig", Journal);
        try
        {
            foreach (var f in patch.files.Where(f => f.old != f.sha).OrderBy(f => f.path == VersionFile))
            {
                SafePath(f.path);
                Directory.CreateDirectory(Path.GetDirectoryName(Path.GetFullPath(f.path)));
                if (File.Exists(f.path)) Move(f.path, Temp(f, ".old"));
                if (f.sha != null) Move(Temp(f, ".new"), f.path);
            }
            File.Delete(Journal);
        }
        catch { Rollback(patch); throw; }
    }

    static void Cleanup()
    {
        if (File.Exists(Journal) || !Directory.Exists(Work)) return;
        foreach (string file in Directory.GetFiles(Work))
        {
            string name = Path.GetFileName(file);
            if (name == "data" || name == "checked.sig" || name.EndsWith(".new") || name.EndsWith(".old"))
            {
                try { File.Delete(file); } catch (IOException) {} catch (UnauthorizedAccessException) {}
            }
        }
    }

    static void Launch()
    {
        Process.Start(new ProcessStartInfo(Path.GetFullPath(Launcher)) { UseShellExecute = false });
    }

    static int Run()
    {
        SafePath(Work);
        if (File.Exists(Journal))
        {
            if (Game != null) return 7;
            Rollback(Authenticate(File.ReadAllText(Journal)));
            Cleanup();
            return 7;
        }
        if (!File.Exists(Launcher)) return 3;
        string source = File.Exists(VersionFile) ? File.ReadAllText(VersionFile).Trim() : "0.0.3";
        Version local = Parse(source);
        Status("checking");
        ServicePointManager.SecurityProtocol = SecurityProtocolType.Tls12;
        var release = Json.Deserialize<Dictionary<string,object>>(Text("https://api.github.com/repos/" + Repo + "/releases/latest"));
        string tag = (string)release["tag_name"];
        Check(tag.StartsWith("V") && !(bool)release["prerelease"] && !(bool)release["draft"]);
        string target = tag.Substring(1);
        if (Parse(target) <= local) return 0;
        string url = "https://github.com/" + Repo + "/releases/download/" + tag + "/Anzu-" + source + "-to-" + target;
        string envelope = Text(url + ".sig");
        Patch patch = Authenticate(envelope);
        Check(patch.source == source && patch.target == target);
        Directory.CreateDirectory(Work);
        Cleanup();
        long required = patch.size + patch.files.Where(f => f.old != f.sha).Sum(f => f.size);
        if (new DriveInfo(Path.GetPathRoot(Environment.CurrentDirectory)).AvailableFreeSpace < required + 67108864) return 5;
        using (var output = File.Open(Work + "/data", FileMode.CreateNew, FileAccess.Write))
            Fetch(url + ".delta", output, patch.size, true);
        Status("verify 0");
        Check(Hash(Work + "/data") == patch.sha);
        BuildFiles(patch);
        File.WriteAllText(Work + "/checked.sig", envelope);
        if (Game != null)
        {
            if (Game.HasExited) return 1;
            Status("ready");
            if (!Game.WaitForExit(120000)) return 1;
            Thread.Sleep(750);
        }
        Installing = true;
        Apply(patch);
        Launch();
        return 0;
    }

    static int Main(string[] args)
    {
        Environment.CurrentDirectory = AppDomain.CurrentDomain.BaseDirectory;
        int code = 1;
        using (var gate = new Mutex(false, @"Local\AnzuUE5OnlineUpdate"))
        {
            try
            {
                try { if (!gate.WaitOne(0)) return 6; } catch (AbandonedMutexException) {}
                if (args.Length != 0)
                {
                    Check(args.Length == 2 && args[0] == "--game");
                    Game = Process.GetProcessById(int.Parse(args[1]));
                    Check(Game.ProcessName == "AnzuUE5-Win64-Shipping");
                }
                code = Run();
            }
            catch (WebException e)
            {
                var r = e.Response as HttpWebResponse;
                code = r != null && r.StatusCode == HttpStatusCode.NotFound ? 3 : 2;
            }
            catch (InvalidDataException) { code = 4; }
            catch (CryptographicException) { code = 4; }
            catch (IOException) { code = 5; }
            catch (UnauthorizedAccessException) { code = 5; }
            catch (Exception) { code = 1; }
            finally
            {
                if (Game != null) Game.Dispose();
            }
            if (Installing && code != 0 && !File.Exists(Journal))
            {
                try { Launch(); } catch (Exception) {}
            }
            if (Game == null || (Installing && code != 0))
            {
                string[] tips = { "已是最新版本。", "更新失败，请稍后再试。", "连接 GitHub 失败，请稍后重试。",
                    "请把更新器放在 AnzuUE5.exe 旁。如无匹配增量包，请下载完整包。", "文件校验失败，请检查游戏文件或重新下载完整包。",
                    "请关闭其他游戏实例，检查写入权限及剩余空间。", "正在更新。", "已恢复上一次安装，请重新检查更新。" };
                if (code != 0 || !Installing) MessageBox.Show(tips[code], "Anzu Edition");
            }
            try { SafePath(Work); Cleanup(); } catch (Exception) {}
        }
        return code;
    }
}
