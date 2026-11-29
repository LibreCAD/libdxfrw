// Scratch-only AutoCAD 2024 witness. See P8D_XDATA_SCALE_WITNESS.md.
using System;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using Autodesk.AutoCAD.ApplicationServices;
using Autodesk.AutoCAD.DatabaseServices;
using Autodesk.AutoCAD.EditorInput;
using Autodesk.AutoCAD.Geometry;
using Autodesk.AutoCAD.Runtime;

[assembly: CommandClass(typeof(LibdxfrwWitness.XDataScaleWitness))]

namespace LibdxfrwWitness {
    public sealed class XDataScaleWitness {
        private const string AppName = "DXFRW_SCALE_WITNESS";
        private static string Number(double value) { return value.ToString("R", CultureInfo.InvariantCulture); }
        private static string Point(Point3d value) {
            return Number(value.X) + "," + Number(value.Y) + "," + Number(value.Z);
        }
        private static void Log(TextWriter log, string key, object value) {
            string text = value == null ? "<null>" : Convert.ToString(value, CultureInfo.InvariantCulture);
            log.WriteLine(key + "=" + text.Replace("\r", "\\r").Replace("\n", "\\n"));
            log.Flush();
        }
        private static string Hash(string path) {
            using (var sha = SHA256.Create())
            using (var stream = File.OpenRead(path))
                return BitConverter.ToString(sha.ComputeHash(stream)).Replace("-", "").ToLowerInvariant();
        }
        private static Matrix3d Scale(double x, double y, double z) {
            return new Matrix3d(new double[] { x, 0, 0, 0, 0, y, 0, 0, 0, 0, z, 0, 0, 0, 0, 1 });
        }
        private static string Snapshot(Line line) {
            using (ResultBuffer data = line.GetXDataForApplication(AppName)) {
                if (data == null) throw new InvalidOperationException("Missing witness XDATA");
                var parts = new System.Collections.Generic.List<string>();
                foreach (TypedValue item in data.AsArray()) {
                    string value = item.Value is Point3d ? Point((Point3d)item.Value)
                        : item.Value is double ? Number((double)item.Value)
                        : Convert.ToString(item.Value, CultureInfo.InvariantCulture);
                    parts.Add(item.TypeCode.ToString(CultureInfo.InvariantCulture) + ":" + value);
                }
                return "line=" + Point(line.StartPoint) + ";" + Point(line.EndPoint) + "|" + String.Join("|", parts);
            }
        }
        private static ObjectId CreateLine(Database db, double sign) {
            using (Transaction tx = db.TransactionManager.StartTransaction()) {
                var apps = (RegAppTable)tx.GetObject(db.RegAppTableId, OpenMode.ForRead);
                if (!apps.Has(AppName)) {
                    apps.UpgradeOpen();
                    var app = new RegAppTableRecord { Name = AppName };
                    apps.Add(app);
                    tx.AddNewlyCreatedDBObject(app, true);
                }
                var blocks = (BlockTable)tx.GetObject(db.BlockTableId, OpenMode.ForRead);
                var model = (BlockTableRecord)tx.GetObject(blocks[BlockTableRecord.ModelSpace], OpenMode.ForWrite);
                var line = new Line(new Point3d(0, 0, 0), new Point3d(1, 0, 0));
                ObjectId id = model.AppendEntity(line);
                tx.AddNewlyCreatedDBObject(line, true);
                using (var data = new ResultBuffer(
                    new TypedValue(1001, AppName), new TypedValue(1010, new Point3d(1, 2, 3)),
                    new TypedValue(1011, new Point3d(4, 5, 6)), new TypedValue(1012, new Point3d(7, 8, 9)),
                    new TypedValue(1013, new Point3d(0, 1, 0)), new TypedValue(1040, 4.0),
                    new TypedValue(1041, sign * 12.0), new TypedValue(1042, sign * 3.0)))
                    line.XData = data;
                tx.Commit();
                return id;
            }
        }
        private static string ReadLine(Database db, ObjectId id) {
            using (Transaction tx = db.TransactionManager.StartTransaction()) {
                var line = (Line)tx.GetObject(id, OpenMode.ForRead);
                string result = Snapshot(line);
                tx.Commit();
                return result;
            }
        }
        private static void Save(Database db, string prefix, TextWriter log) {
            string dwg = prefix + ".dwg", ascii = prefix + ".dxf", binary = prefix + "-binary.dxf";
            if (File.Exists(dwg) || File.Exists(ascii) || File.Exists(binary))
                throw new IOException("Refusing to replace an existing capture file");
            db.SaveAs(dwg, DwgVersion.AC1032);
            db.DxfOut(ascii, 16, DwgVersion.AC1032);
            db.DxfOut(binary, -1, DwgVersion.AC1032);
            foreach (string path in new[] { dwg, ascii, binary })
                Log(log, "file." + Path.GetFileName(path) + ".sha256", Hash(path));
        }
        private static string Reopen(string dwg, string handle) {
            using (var db = new Database(false, true)) {
                db.ReadDwgFile(dwg, FileOpenMode.OpenForReadAndReadShare, true, null);
                db.CloseInput(true);
                if (handle.StartsWith("0x", StringComparison.OrdinalIgnoreCase)) handle = handle.Substring(2);
                long raw = Int64.Parse(handle, NumberStyles.HexNumber, CultureInfo.InvariantCulture);
                ObjectId id = db.GetObjectId(false, new Handle(raw), 0);
                return ReadLine(db, id);
            }
        }
        private static void Capture(string directory, TextWriter log, string name, double x, double y,
                                    double z, bool entityTransform, double sign) {
            string key = name + (entityTransform ? "-entity" : "-xdata") + (sign < 0 ? "-negative" : "-positive");
            Log(log, key + ".matrix", Number(x) + "," + Number(y) + "," + Number(z));
            Database previous = HostApplicationServices.WorkingDatabase;
            try {
                string handle, after, afterPrefix;
                using (var db = new Database(true, true)) {
                    HostApplicationServices.WorkingDatabase = db;
                    try {
                        ObjectId id = CreateLine(db, sign);
                        handle = id.Handle.ToString();
                        Log(log, key + ".handle", handle);
                        Log(log, key + ".before", ReadLine(db, id));
                        Save(db, Path.Combine(directory, key + "-before"), log);
                        try {
                            using (Transaction tx = db.TransactionManager.StartTransaction()) {
                                var line = (Line)tx.GetObject(id, OpenMode.ForWrite);
                                if (entityTransform) line.TransformBy(Scale(x, y, z));
                                else line.XDataTransformBy(Scale(x, y, z));
                                tx.Commit();
                            }
                        } catch (System.Exception ex) {
                            Log(log, key + ".transform", "REJECTED " + ex.GetType().FullName + " " + ex.Message);
                            return;
                        }
                        after = ReadLine(db, id);
                        Log(log, key + ".transform", "RETURNED");
                        Log(log, key + ".after", after);
                        afterPrefix = Path.Combine(directory, key + "-after");
                        Save(db, afterPrefix, log);
                    } finally {
                        HostApplicationServices.WorkingDatabase = previous;
                    }
                }
                string reopened = Reopen(afterPrefix + ".dwg", handle);
                Log(log, key + ".reopened", reopened);
                Log(log, key + ".reopenExact", String.Equals(after, reopened, StringComparison.Ordinal));
            } catch (System.Exception ex) {
                Log(log, key + ".capture", "INCOMPLETE " + ex.GetType().FullName + " " + ex.Message);
            } finally {
                HostApplicationServices.WorkingDatabase = previous;
            }
        }
        [CommandMethod("DXFRW_XDATA_SCALE")]
        public void Run() {
            Document doc = Autodesk.AutoCAD.ApplicationServices.Application.DocumentManager.MdiActiveDocument;
            Editor editor = doc.Editor;
            var request = new PromptStringOptions("\nExisting scratch parent directory: ") { AllowSpaces = true };
            PromptResult input = editor.GetString(request);
            if (input.Status != PromptStatus.OK) return;
            try {
                string parent = Path.GetFullPath(input.StringResult.Trim().Trim('"'));
                if (!Directory.Exists(parent)) throw new IOException("Scratch parent must already exist");
                string directory = Path.Combine(parent, "dxfrw-xdata-scale-" + Guid.NewGuid().ToString("N"));
                if (Directory.Exists(directory)) throw new IOException("Scratch directory already exists");
                Directory.CreateDirectory(directory);
                using (var file = new FileStream(Path.Combine(directory, "capture.log"), FileMode.CreateNew, FileAccess.Write))
                using (var log = new StreamWriter(file)) {
                    Log(log, "status", "CAPTURE_ONLY_NOT_QUALIFIED");
                    Log(log, "acadver", Autodesk.AutoCAD.ApplicationServices.Application.GetSystemVariable("ACADVER"));
                    Log(log, "os", Environment.OSVersion.VersionString);
                    Log(log, "managedAssembly", typeof(Database).Assembly.FullName);
                    Log(log, "pluginSha256", Hash(Assembly.GetExecutingAssembly().Location));
                    foreach (double sign in new[] { 1.0, -1.0 })
                        foreach (bool entity in new[] { false, true }) {
                            Capture(directory, log, "uniform", 2, 2, 2, entity, sign);
                            Capture(directory, log, "xy-uniform", 2, 2, 1, entity, sign);
                            Capture(directory, log, "nonuniform", 2, 3, 1, entity, sign);
                            Capture(directory, log, "reflection", -1, 2, 1, entity, sign);
                            Capture(directory, log, "negative-uniform", -2, -2, -2, entity, sign);
                            Capture(directory, log, "zero", 0, 0, 0, entity, sign);
                        }
                    Log(log, "captureFinished", true);
                }
                editor.WriteMessage("\nCapture written to " + directory + "; inspect the log and reopen evidence.");
            } catch (System.Exception ex) {
                editor.WriteMessage("\nCapture incomplete: " + ex.GetType().FullName + " " + ex.Message);
            }
        }
    }
}
