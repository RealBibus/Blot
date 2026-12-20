using System;
using System.Diagnostics;
using System.Drawing;
using System.Drawing.Drawing2D;
using System.Drawing.Text;
using System.IO;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;

[assembly: AssemblyTitle("Blot Installer")]
[assembly: AssemblyDescription("Source-available OBS Studio plugin installer")]
[assembly: AssemblyCompany("RealBibus")]
[assembly: AssemblyProduct("Blot")]
[assembly: AssemblyCopyright("Copyright (c) RealBibus")]
[assembly: AssemblyVersion("1.0.0.0")]
[assembly: AssemblyFileVersion("1.0.0.0")]

namespace BlotSetup
{
    internal static class Program
    {
        [STAThread]
        private static void Main(string[] args)
        {
            bool silent = false;
            if (args != null)
            {
                foreach (string arg in args)
                {
                    if (string.Equals(arg, "/S", StringComparison.OrdinalIgnoreCase) ||
                        string.Equals(arg, "/VERYSILENT", StringComparison.OrdinalIgnoreCase))
                        silent = true;
                }
            }

            if (silent)
            {
                try
                {
                    if (!Installer.RequestObsClose())
                        throw new InvalidOperationException("OBS Studio is running.");
                    Installer.Install(null);
                    Environment.Exit(0);
                }
                catch
                {
                    Environment.Exit(1);
                }
            }

            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Application.Run(new MainForm());
        }
    }

    internal static class Installer
    {
        public static bool IsObsRunning()
        {
            return Process.GetProcessesByName("obs64").Length > 0;
        }

        public static bool RequestObsClose()
        {
            Process[] processes = Process.GetProcessesByName("obs64");
            if (processes.Length == 0)
                return true;

            foreach (Process process in processes)
            {
                try
                {
                    process.CloseMainWindow();
                }
                catch
                {
                }
            }

            for (int i = 0; i < 20; i++)
            {
                if (!IsObsRunning())
                    return true;
                Thread.Sleep(200);
            }

            return !IsObsRunning();
        }

        public static void Install(Action<int, string> report)
        {
            Notify(report, 4, "Preparing plugin files...");

            string target = Path.Combine(
                Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData),
                "obs-studio",
                "plugins",
                "blot");

            Directory.CreateDirectory(Path.Combine(target, "bin", "64bit"));
            Directory.CreateDirectory(Path.Combine(target, "data", "locale"));

            Notify(report, 28, "Installing blot.dll...");
            WriteResource("BlotSetup.Resources.blot.dll", Path.Combine(target, "bin", "64bit", "blot.dll"));

            Notify(report, 58, "Installing effect...");
            WriteResource("BlotSetup.Resources.blot.effect", Path.Combine(target, "data", "blot.effect"));

            Notify(report, 82, "Installing locale...");
            WriteResource("BlotSetup.Resources.en-US.ini", Path.Combine(target, "data", "locale", "en-US.ini"));

            Notify(report, 100, "Done.");
        }

        private static void Notify(Action<int, string> report, int progress, string message)
        {
            if (report != null)
                report(progress, message);
        }

        private static void WriteResource(string name, string path)
        {
            using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
            {
                if (stream == null)
                    throw new FileNotFoundException(name);
                using (FileStream file = new FileStream(path, FileMode.Create, FileAccess.Write, FileShare.None))
                {
                    stream.CopyTo(file);
                }
            }
        }
    }

    internal class MainForm : Form
    {
        [DllImport("dwmapi.dll")]
        private static extern int DwmSetWindowAttribute(IntPtr hwnd, int attribute, ref int value, int size);

        [DllImport("user32.dll")]
        private static extern bool ReleaseCapture();

        [DllImport("user32.dll")]
        private static extern IntPtr SendMessage(IntPtr hwnd, uint message, IntPtr wParam, IntPtr lParam);

        private readonly Bitmap _background;
        private readonly RoundedButton _installButton;
        private readonly RoundedButton _closeButton;
        private readonly ProgressPanel _progress;
        private readonly Label _status;
        private bool _done;

        public MainForm()
        {
            _background = LoadBitmap("BlotSetup.Resources.installer-bg.png");
            Text = "Blot Installer";
            ClientSize = new Size(900, 560);
            StartPosition = FormStartPosition.CenterScreen;
            FormBorderStyle = FormBorderStyle.None;
            BackColor = Color.FromArgb(12, 16, 22);
            DoubleBuffered = true;

            _progress = new ProgressPanel();
            _progress.Location = new Point(86, 445);
            _progress.Size = new Size(570, 8);

            _status = new Label();
            _status.Location = new Point(86, 465);
            _status.Size = new Size(570, 28);
            _status.BackColor = Color.Transparent;
            _status.ForeColor = Color.FromArgb(174, 192, 211);
            _status.Font = new Font("Segoe UI", 13f);
            _status.Text = "Ready to install";

            _installButton = new RoundedButton();
            _installButton.Location = new Point(692, 464);
            _installButton.Size = new Size(152, 48);
            _installButton.Text = "INSTALL";
            _installButton.Font = new Font("Segoe UI Semibold", 14f, FontStyle.Bold);
            _installButton.BaseColor = Color.FromArgb(54, 211, 153);
            _installButton.HoverColor = Color.FromArgb(80, 229, 174);
            _installButton.TextColor = Color.FromArgb(8, 24, 20);
            _installButton.Click += InstallButton_Click;

            _closeButton = new RoundedButton();
            _closeButton.Location = new Point(850, 24);
            _closeButton.Size = new Size(28, 28);
            _closeButton.Text = "×";
            _closeButton.Font = new Font("Segoe UI", 17f);
            _closeButton.BaseColor = Color.FromArgb(30, 39, 51);
            _closeButton.HoverColor = Color.FromArgb(45, 58, 74);
            _closeButton.TextColor = Color.FromArgb(174, 192, 211);
            _closeButton.Click += delegate { Close(); };

            Controls.Add(_progress);
            Controls.Add(_status);
            Controls.Add(_installButton);
            Controls.Add(_closeButton);

            MouseDown += Form_MouseDown;
            KeyPreview = true;
            KeyDown += MainForm_KeyDown;

            if (Installer.IsObsRunning())
            {
                _status.Text = "OBS Studio is running";
                _installButton.Text = "CLOSE OBS";
            }
        }

        private void MainForm_KeyDown(object sender, KeyEventArgs e)
        {
            if (e.KeyCode == Keys.Enter)
            {
                e.SuppressKeyPress = true;
                InstallButton_Click(this, EventArgs.Empty);
            }
            else if (e.KeyCode == Keys.Escape)
            {
                Close();
            }
        }

        protected override void OnLoad(EventArgs e)
        {
            base.OnLoad(e);
            using (GraphicsPath path = new GraphicsPath())
            {
                int radius = 18;
                path.AddArc(0, 0, radius, radius, 180, 90);
                path.AddArc(ClientSize.Width - radius, 0, radius, radius, 270, 90);
                path.AddArc(ClientSize.Width - radius, ClientSize.Height - radius, radius, radius, 0, 90);
                path.AddArc(0, ClientSize.Height - radius, radius, radius, 90, 90);
                path.CloseFigure();
                Region = new Region(path);
            }

            int corner = 2;
            DwmSetWindowAttribute(Handle, 33, ref corner, sizeof(int));
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            Graphics g = e.Graphics;
            g.SmoothingMode = SmoothingMode.AntiAlias;
            g.TextRenderingHint = TextRenderingHint.AntiAliasGridFit;

            g.DrawImage(_background, ClientRectangle);

            using (SolidBrush overlay = new SolidBrush(Color.FromArgb(205, 10, 14, 20)))
                g.FillRectangle(overlay, ClientRectangle);

            using (LinearGradientBrush glow = new LinearGradientBrush(
                new Point(0, 0),
                new Point(Width, Height),
                Color.FromArgb(52, 54, 211, 153),
                Color.FromArgb(0, 10, 14, 20)))
                g.FillRectangle(glow, ClientRectangle);

            DrawText(g, "Blot", 68, 40, 420, 60, "Segoe UI Semibold", 46f, FontStyle.Bold, Color.FromArgb(245, 249, 252), StringAlignment.Near);
            DrawText(g, "OBS Studio plugin installer", 70, 102, 520, 28, "Segoe UI", 17f, FontStyle.Regular, Color.FromArgb(166, 185, 205), StringAlignment.Near);

            FillRound(g, 716, 52, 144, 38, 19, Color.FromArgb(24, 36, 49));
            DrawRound(g, 716, 52, 144, 38, 19, Color.FromArgb(54, 211, 153), 2);
            DrawText(g, "SOURCE AVAILABLE", 716, 52, 144, 38, "Segoe UI Semibold", 11f, FontStyle.Bold, Color.FromArgb(109, 233, 181), StringAlignment.Center);

            FillRound(g, 56, 160, 788, 266, 18, Color.FromArgb(230, 20, 26, 35));
            DrawRound(g, 56, 160, 788, 266, 18, Color.FromArgb(42, 54, 69), 2);

            DrawText(g, "INSTALL LOCATION", 86, 190, 500, 24, "Segoe UI Semibold", 12f, FontStyle.Bold, Color.FromArgb(111, 133, 158), StringAlignment.Near);
            DrawText(g, "%ProgramData%\\obs-studio\\plugins\\blot", 86, 222, 700, 34, "Consolas", 17f, FontStyle.Regular, Color.FromArgb(240, 246, 251), StringAlignment.Near);
            DrawText(g, "Installs blot.dll, blot.effect and the English locale.", 86, 274, 700, 28, "Segoe UI", 14f, FontStyle.Regular, Color.FromArgb(166, 185, 205), StringAlignment.Near);
            DrawText(g, "No telemetry. No cloud. No extra OBS window.", 86, 308, 700, 28, "Segoe UI", 14f, FontStyle.Regular, Color.FromArgb(166, 185, 205), StringAlignment.Near);
            DrawText(g, "Restart OBS Studio after installation.", 86, 354, 700, 28, "Segoe UI Semibold", 14f, FontStyle.Bold, Color.FromArgb(109, 233, 181), StringAlignment.Near);

            DrawText(g, "Blot 1.0.0   •   REALBIBUS LICENSE   •   OBS Studio 28+", 56, 524, 560, 22, "Segoe UI", 11f, FontStyle.Regular, Color.FromArgb(105, 124, 145), StringAlignment.Near);
        }

        private static Bitmap LoadBitmap(string name)
        {
            using (Stream stream = Assembly.GetExecutingAssembly().GetManifestResourceStream(name))
            {
                if (stream == null)
                    throw new FileNotFoundException(name);
                return new Bitmap(stream);
            }
        }

        private static void FillRound(Graphics g, int x, int y, int w, int h, int radius, Color color)
        {
            using (GraphicsPath path = RoundPath(x, y, w, h, radius))
            using (SolidBrush brush = new SolidBrush(color))
                g.FillPath(brush, path);
        }

        private static void DrawRound(Graphics g, int x, int y, int w, int h, int radius, Color color, int width)
        {
            using (GraphicsPath path = RoundPath(x, y, w, h, radius))
            using (Pen pen = new Pen(color, width))
                g.DrawPath(pen, path);
        }

        private static GraphicsPath RoundPath(int x, int y, int w, int h, int radius)
        {
            GraphicsPath path = new GraphicsPath();
            path.AddArc(x, y, radius, radius, 180, 90);
            path.AddArc(x + w - radius, y, radius, radius, 270, 90);
            path.AddArc(x + w - radius, y + h - radius, radius, radius, 0, 90);
            path.AddArc(x, y + h - radius, radius, radius, 90, 90);
            path.CloseFigure();
            return path;
        }

        private static void DrawText(Graphics g, string text, int x, int y, int w, int h, string family, float size, FontStyle style, Color color, StringAlignment alignment)
        {
            using (Font font = new Font(family, size, style, GraphicsUnit.Pixel))
            using (SolidBrush brush = new SolidBrush(color))
            {
                StringFormat format = new StringFormat();
                format.Alignment = alignment;
                format.LineAlignment = StringAlignment.Center;
                RectangleF rect = new RectangleF(x, y, w, h);
                g.DrawString(text, font, brush, rect, format);
                format.Dispose();
            }
        }

        private void Form_MouseDown(object sender, MouseEventArgs e)
        {
            if (e.Button == MouseButtons.Left)
            {
                ReleaseCapture();
                SendMessage(Handle, 0x00A1, new IntPtr(2), IntPtr.Zero);
            }
        }

        private void InstallButton_Click(object sender, EventArgs e)
        {
            if (_done)
            {
                Close();
                return;
            }

            _installButton.Enabled = false;

            if (Installer.IsObsRunning())
            {
                _status.Text = "Closing OBS Studio...";
                Thread closer = new Thread(new ThreadStart(CloseObsWorker));
                closer.IsBackground = true;
                closer.Start();
                return;
            }

            Thread worker = new Thread(new ThreadStart(InstallWorker));
            worker.IsBackground = true;
            worker.Start();
        }

        private void CloseObsWorker()
        {
            bool closed = Installer.RequestObsClose();
            BeginInvoke((Action)delegate
            {
                if (closed)
                {
                    _status.Text = "OBS Studio closed. Ready to install.";
                    _status.ForeColor = Color.FromArgb(109, 233, 181);
                    _installButton.Text = "INSTALL";
                }
                else
                {
                    _status.Text = "Close OBS Studio manually, then press RETRY.";
                    _status.ForeColor = Color.FromArgb(255, 196, 117);
                    _installButton.Text = "RETRY";
                }
                _installButton.Enabled = true;
            });
        }

        private void InstallWorker()
        {
            try
            {
                Installer.Install(delegate(int progress, string message) { Step(progress, message); });

                _done = true;
                BeginInvoke((Action)delegate
                {
                    _progress.Value = 100;
                    _status.Text = "Installed. Start OBS Studio to load Blot.";
                    _status.ForeColor = Color.FromArgb(109, 233, 181);
                    _installButton.Text = "CLOSE";
                    _installButton.Enabled = true;
                });
            }
            catch (Exception ex)
            {
                BeginInvoke((Action)delegate
                {
                    _status.Text = "Installation failed.";
                    _status.ForeColor = Color.FromArgb(255, 128, 128);
                    _installButton.Enabled = true;
                    MessageBox.Show(this, ex.Message, "Blot installer", MessageBoxButtons.OK, MessageBoxIcon.Error);
                });
            }
        }

        private void Step(int progress, string message)
        {
            BeginInvoke((Action)delegate
            {
                _progress.Value = progress;
                _status.Text = message;
            });
            Thread.Sleep(220);
        }
    }

    internal class RoundedButton : Panel
    {
        private bool _hover;

        public Color BaseColor { get; set; }
        public Color HoverColor { get; set; }
        public Color TextColor { get; set; }

        public RoundedButton()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer, true);
            BackColor = Color.Transparent;
            BaseColor = Color.FromArgb(54, 211, 153);
            HoverColor = Color.FromArgb(80, 229, 174);
            TextColor = Color.White;
            MouseEnter += delegate { _hover = true; Invalidate(); };
            MouseLeave += delegate { _hover = false; Invalidate(); };
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            Color fill = Enabled && _hover ? HoverColor : BaseColor;
            if (!Enabled)
                fill = Color.FromArgb(64, 76, 91);

            using (GraphicsPath path = RoundPath(0, 0, Width, Height, Math.Min(14, Height / 2)))
            using (SolidBrush brush = new SolidBrush(fill))
                e.Graphics.FillPath(brush, path);

            using (SolidBrush textBrush = new SolidBrush(Enabled ? TextColor : Color.FromArgb(120, 133, 148)))
            {
                StringFormat format = new StringFormat();
                format.Alignment = StringAlignment.Center;
                format.LineAlignment = StringAlignment.Center;
                e.Graphics.DrawString(Text, Font, textBrush, ClientRectangle, format);
                format.Dispose();
            }
        }

        private static GraphicsPath RoundPath(int x, int y, int w, int h, int radius)
        {
            GraphicsPath path = new GraphicsPath();
            path.AddArc(x, y, radius, radius, 180, 90);
            path.AddArc(x + w - radius, y, radius, radius, 270, 90);
            path.AddArc(x + w - radius, y + h - radius, radius, radius, 0, 90);
            path.AddArc(x, y + h - radius, radius, radius, 90, 90);
            path.CloseFigure();
            return path;
        }
    }

    internal class ProgressPanel : Panel
    {
        private int _value;

        public int Value
        {
            get { return _value; }
            set
            {
                _value = Math.Max(0, Math.Min(100, value));
                Invalidate();
            }
        }

        public ProgressPanel()
        {
            SetStyle(ControlStyles.AllPaintingInWmPaint | ControlStyles.UserPaint | ControlStyles.OptimizedDoubleBuffer, true);
            BackColor = Color.Transparent;
        }

        protected override void OnPaint(PaintEventArgs e)
        {
            e.Graphics.SmoothingMode = SmoothingMode.AntiAlias;
            using (GraphicsPath background = RoundPath(0, 0, Width, Height, Height / 2))
            using (SolidBrush brush = new SolidBrush(Color.FromArgb(44, 56, 70)))
                e.Graphics.FillPath(brush, background);

            int width = (int)Math.Round(Width * _value / 100.0);
            if (width > 0)
            {
                using (GraphicsPath fill = RoundPath(0, 0, width, Height, Height / 2))
                using (SolidBrush brush = new SolidBrush(Color.FromArgb(54, 211, 153)))
                    e.Graphics.FillPath(brush, fill);
            }
        }

        private static GraphicsPath RoundPath(int x, int y, int w, int h, int radius)
        {
            GraphicsPath path = new GraphicsPath();
            path.AddArc(x, y, radius, radius, 180, 90);
            path.AddArc(x + w - radius, y, radius, radius, 270, 90);
            path.AddArc(x + w - radius, y + h - radius, radius, radius, 0, 90);
            path.AddArc(x, y + h - radius, radius, radius, 90, 90);
            path.CloseFigure();
            return path;
        }
    }
}
