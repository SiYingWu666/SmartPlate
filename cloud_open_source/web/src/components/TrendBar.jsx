export default function TrendBar({ label, value, max, color = "emerald" }) {
  const height = Math.max(14, Math.round((value / Math.max(max, 1)) * 100));
  const colorClass = color === "cyan" ? "from-cyan-400 to-blue-500" : "from-emerald-400 to-teal-600";

  return (
    <div className="flex min-w-0 flex-1 flex-col items-center gap-3">
      <div className="flex h-44 w-full items-end rounded-2xl bg-slate-100/75 px-2 py-2">
        <div
          className={`w-full rounded-xl bg-gradient-to-t ${colorClass} shadow-lg shadow-emerald-900/10 transition-all duration-500 hover:brightness-110`}
          style={{ height: `${height}%` }}
          title={`${label}: ${value} kcal`}
        />
      </div>
      <div className="text-center">
        <p className="text-sm font-black text-slate-900">{value}</p>
        <p className="text-xs font-semibold text-slate-500">{label}</p>
      </div>
    </div>
  );
}
