export default function StatCard({ title, value, unit, helper, icon: Icon, tone = "emerald" }) {
  const tones = {
    emerald: "from-emerald-500 to-teal-500 text-emerald-700 bg-emerald-50",
    cyan: "from-cyan-500 to-sky-500 text-cyan-700 bg-cyan-50",
    blue: "from-blue-600 to-indigo-600 text-blue-700 bg-blue-50",
    amber: "from-amber-400 to-orange-500 text-amber-700 bg-amber-50",
  };

  return (
    <article className="panel p-5">
      <div className="flex items-start justify-between gap-4">
        <div className="flex flex-col gap-2">
          <p className="muted-label">{title}</p>
          <div className="flex items-end gap-2">
            <strong className="text-3xl font-black text-slate-950">{value}</strong>
            {unit ? <span className="pb-1 text-sm font-semibold text-slate-500">{unit}</span> : null}
          </div>
          <p className="text-sm leading-6 text-slate-500">{helper}</p>
        </div>
        {Icon ? (
          <div className={`rounded-2xl ${tones[tone].split(" ").slice(2).join(" ")} p-3`}>
            <Icon className="size-5" aria-hidden="true" />
          </div>
        ) : null}
      </div>
      <div className={`mt-5 h-1.5 rounded-full bg-gradient-to-r ${tones[tone].split(" ").slice(0, 2).join(" ")}`} />
    </article>
  );
}
