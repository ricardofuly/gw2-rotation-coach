/** Downloads the Elite Insights JSON of a dps.report log (the API allows CORS). */
export async function fetchDpsReport(permalink: string): Promise<unknown> {
  const url = `https://dps.report/getJson?permalink=${encodeURIComponent(permalink.trim())}`;
  let res: Response;
  try {
    res = await fetch(url);
  } catch {
    throw new Error("Could not reach dps.report. Download the JSON log and upload the file instead.");
  }
  if (!res.ok) throw new Error(`dps.report returned ${res.status}. Check the link or upload the JSON file.`);
  return res.json();
}
