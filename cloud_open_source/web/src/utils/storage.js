import { createSampleRecords } from "../data/sampleMeals";

const STORAGE_KEY = "smart-plate-records";
const STORAGE_VERSION_KEY = "smart-plate-records-version";
const STORAGE_VERSION = "2026-07-09-laozhang-before-after-meal";

function readRecords() {
  try {
    const raw = localStorage.getItem(STORAGE_KEY);
    return raw ? JSON.parse(raw) : [];
  } catch (error) {
    console.warn("Failed to read meal records from localStorage.", error);
    return [];
  }
}

function writeRecords(records) {
  localStorage.setItem(STORAGE_KEY, JSON.stringify(records));
}

export function getRecords() {
  const hasStoredRecords = localStorage.getItem(STORAGE_KEY) !== null;
  const storedVersion = localStorage.getItem(STORAGE_VERSION_KEY);
  const records = readRecords();

  if (!hasStoredRecords || records.length < 30 || storedVersion !== STORAGE_VERSION) {
    return seedSampleRecords();
  }

  return records.sort((a, b) => new Date(b.createdAt) - new Date(a.createdAt));
}

export function saveRecord(record) {
  const nextRecords = [record, ...readRecords()];
  writeRecords(nextRecords);
  return record;
}

export function deleteRecord(id) {
  const nextRecords = readRecords().filter((record) => record.id !== id);
  writeRecords(nextRecords);
  return nextRecords;
}

export function clearRecords() {
  writeRecords([]);
  return [];
}

export function seedSampleRecords() {
  const sampleRecords = createSampleRecords();
  writeRecords(sampleRecords);
  localStorage.setItem(STORAGE_VERSION_KEY, STORAGE_VERSION);
  return sampleRecords.sort((a, b) => new Date(b.createdAt) - new Date(a.createdAt));
}
