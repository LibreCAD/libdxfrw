using ACadSharp;
using ACadSharp.IO;
using ACadSharp.Objects;
if (args.Length != 1) throw new ArgumentException("expected one source");
var doc = DwgReader.Read(args[0]);
if (doc.RootDictionary[CadDictionary.AcadFieldList] is not FieldList list) throw new InvalidDataException("no fields");
foreach (var f in list.Fields) {
 if (!f.Values.TryGetValue("ObjectPropertyId", out var value)) continue;
 var obj = value.Value as CadObject;
 Console.WriteLine($"FIELD {f.Handle:X} TYPE {value.ValueType} TARGET {(obj == null ? "null" : obj.Handle.ToString("X"))} OBJECTS {string.Join(',',f.CadObjects.Select(o => o.Handle.ToString("X")))}");
}
