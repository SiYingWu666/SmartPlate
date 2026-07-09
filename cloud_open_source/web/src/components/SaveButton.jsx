import { CheckCircle2, Loader2, Save } from "lucide-react";

export default function SaveButton({ state, onClick }) {
  const isSaving = state === "saving";
  const isSaved = state === "saved";

  return (
    <button
      type="button"
      onClick={onClick}
      disabled={isSaving}
      className="inline-flex min-h-12 items-center justify-center gap-2 rounded-xl bg-gradient-to-r from-emerald-500 to-cyan-500 px-6 text-sm font-black text-white shadow-lg shadow-emerald-700/20 transition duration-200 hover:-translate-y-0.5 hover:shadow-xl disabled:cursor-not-allowed disabled:opacity-80"
    >
      {isSaving ? <Loader2 className="size-5 animate-spin" aria-hidden="true" /> : null}
      {isSaved ? <CheckCircle2 className="size-5" aria-hidden="true" /> : null}
      {!isSaving && !isSaved ? <Save className="size-5" aria-hidden="true" /> : null}
      {isSaving ? "同步中..." : isSaved ? "记录已同步" : "同步本次用餐数据"}
    </button>
  );
}
