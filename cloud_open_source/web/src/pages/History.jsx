import { Database, RotateCcw, Trash2 } from "lucide-react";
import { useMemo, useState } from "react";

const PAGE_SIZE = 6;

export default function History({ records, onDelete, onClear, onSeed }) {
  const [page, setPage] = useState(1);
  const totalPages = Math.max(1, Math.ceil(records.length / PAGE_SIZE));
  const visibleRecords = useMemo(() => {
    const safePage = Math.min(page, totalPages);
    const start = (safePage - 1) * PAGE_SIZE;
    return records.slice(start, start + PAGE_SIZE);
  }, [page, records, totalPages]);
  const pages = Array.from({ length: Math.min(5, totalPages) }, (_, index) => index + 1);

  function handleSeed() {
    onSeed();
    setPage(1);
  }

  function handleClear() {
    onClear();
    setPage(1);
  }

  return (
    <div className="panel overflow-hidden">
      <div className="flex flex-col gap-4 border-b border-slate-100 p-6 lg:flex-row lg:items-center lg:justify-between">
        <div>
          <p className="muted-label">历史记录</p>
          <h2 className="mt-2 text-2xl font-black text-slate-950">历史饮食记录</h2>
        </div>
        <div className="flex flex-wrap gap-3">
          <button type="button" onClick={handleSeed} className="btn-secondary">
            <Database className="size-4" aria-hidden="true" />
            导入历史记录
          </button>
          <button type="button" onClick={handleClear} className="btn-secondary">
            <RotateCcw className="size-4" aria-hidden="true" />
            清空本地记录
          </button>
        </div>
      </div>

      <div className="overflow-x-auto">
        <table className="min-w-full text-left text-sm">
          <thead className="bg-slate-50 text-xs uppercase tracking-[0.12em] text-slate-500">
            <tr>
              <th className="px-6 py-4 font-black">用餐时间</th>
              <th className="px-6 py-4 font-black">菜品</th>
              <th className="px-6 py-4 font-black">总重量</th>
              <th className="px-6 py-4 font-black">总热量</th>
              <th className="px-6 py-4 font-black">平均温度</th>
              <th className="px-6 py-4 font-black">状态</th>
              <th className="px-6 py-4 font-black">操作</th>
            </tr>
          </thead>
          <tbody className="divide-y divide-slate-100">
            {records.length === 0 ? (
              <tr>
                <td colSpan="7" className="px-6 py-10 text-center text-slate-500">
                  暂无记录，可点击“导入历史记录”同步用餐数据。
                </td>
              </tr>
            ) : (
              visibleRecords.map((record) => (
                <tr key={record.id} className="transition hover:bg-emerald-50/60">
                  <td className="whitespace-nowrap px-6 py-4 font-semibold text-slate-700">
                    {new Date(record.createdAt).toLocaleString("zh-CN", { hour12: false })}
                  </td>
                  <td className="px-6 py-4">
                    <div className="flex max-w-md flex-wrap gap-2">
                      {record.items.map((item) => (
                        <span key={`${record.id}-${item.name}`} className="rounded-full bg-slate-100 px-3 py-1 text-xs font-bold text-slate-700">
                          {item.name}
                        </span>
                      ))}
                    </div>
                  </td>
                  <td className="whitespace-nowrap px-6 py-4 font-bold text-slate-900">{record.totalWeight}g</td>
                  <td className="whitespace-nowrap px-6 py-4 font-bold text-emerald-700">{record.totalCalories}kcal</td>
                  <td className="whitespace-nowrap px-6 py-4 font-bold text-slate-900">{record.averageTemperature}℃</td>
                  <td className="whitespace-nowrap px-6 py-4">
                    <span className={record.status === "温度偏低" ? "status-warn" : "status-ok"}>{record.status}</span>
                  </td>
                  <td className="whitespace-nowrap px-6 py-4">
                    <button type="button" onClick={() => onDelete(record.id)} className="delete-button" aria-label={`删除 ${record.id}`}>
                      <Trash2 className="size-4" aria-hidden="true" />
                      删除
                    </button>
                  </td>
                </tr>
              ))
            )}
          </tbody>
        </table>
      </div>
      {records.length > 0 ? (
        <div className="flex flex-col gap-3 border-t border-slate-100 px-6 py-4 sm:flex-row sm:items-center sm:justify-between">
          <p className="text-sm font-semibold text-slate-500">
            共 {records.length} 条记录，每页 {PAGE_SIZE} 条
          </p>
          <div className="flex flex-wrap gap-2">
            {pages.map((item) => (
              <button
                key={item}
                type="button"
                onClick={() => setPage(item)}
                className={`min-h-10 min-w-10 rounded-xl px-3 text-sm font-black transition hover:-translate-y-0.5 ${
                  page === item ? "bg-emerald-500 text-white shadow-lg shadow-emerald-700/20" : "bg-slate-100 text-slate-700 hover:bg-emerald-50"
                }`}
              >
                {item}
              </button>
            ))}
            <button
              type="button"
              onClick={() => setPage((current) => Math.min(totalPages, current + 1))}
              disabled={page >= totalPages}
              className="min-h-10 rounded-xl bg-slate-100 px-4 text-sm font-black text-slate-700 transition hover:-translate-y-0.5 hover:bg-emerald-50 disabled:cursor-not-allowed disabled:opacity-50"
            >
              下一页
            </button>
          </div>
        </div>
      ) : null}
    </div>
  );
}
