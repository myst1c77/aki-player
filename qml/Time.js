.pragma library

function pad(value, digits) {
    return String(value).padStart(digits, "0");
}

function stamp(seconds, ms) {
    const value = Math.max(0, Math.round((Number(seconds) || 0) * 1000));
    const hours = Math.floor(value / 3600000);
    const minutes = Math.floor(value / 60000) % 60;
    const secs = Math.floor(value / 1000) % 60;
    return (hours ? hours + ":" : "") + pad(minutes, 2) + ":" + pad(secs, 2) +
           (ms ? "." + pad(value % 1000, 3) : "");
}

function parse(text) {
    const parts = text.trim().replace(",", ".").split(":");
    if (parts.length > 3 || !/^\d+(\.\d{1,3})?$/.test(parts[parts.length - 1]))
        return -1;
    let result = 0;
    for (let i = 0; i < parts.length; ++i) {
        if (i < parts.length - 1 && !/^\d+$/.test(parts[i]))
            return -1;
        if (i > 0 && Number(parts[i]) >= 60)
            return -1;
        result = result * 60 + Number(parts[i]);
    }
    return isFinite(result) ? result : -1;
}
