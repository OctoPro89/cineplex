let posterCache = JSON.parse(localStorage.getItem("posterCache")) || {};
let activeRequests = 0;
const posterQueue = [];
const MAX_REQUESTS = 4;

function savePosterCache() {
    localStorage.setItem("posterCache", JSON.stringify(posterCache));
}

function cleanTitle(name) {
    if (!name) return "";

    let title = decodeURIComponent(name);

    // remove extension
    title = title.replace(/\.[a-z0-9]{2,4}$/i, "");

    // remove leading [group]
    title = title.replace(/^\[[^\]]+\]\s*/, "");

    // normalize separators
    title = title.replace(/[._]/g, " ");

    // remove bracket blocks
    title = title.replace(/\[[^\]]*\]/g, "");

    // stop parsing when metadata begins
    const stopRegex = /\b(19\d{2}|20\d{2}|S\d{1,2}E\d{1,2}|S\d{1,2}|Season|Part|2160p|1080p|720p|BluRay|BDRip|WEBRip|WEB-DL|x264|x265|H264|H265|HEVC)\b/i;

    const words = title.split(" ");
    let result = [];

    for (const w of words) {
        if (stopRegex.test(w))
            break;

        result.push(w);
    }

    title = result.join(" ");

    // remove empty parentheses
    title = title.replace(/\(\)/g, "");

    // collapse spaces
    title = title.replace(/\s+/g, " ").trim();

    return title;
}

function extractYear(name) {
    const match = name.match(/\b(19|20)\d{2}\b/g);
    if (!match) return null;
    return match[0];
}

function extractEpisode(name) {
    const match = name.match(/S(\d{1,2})E(\d{1,2})/i);
    if (!match) return null;

    return {
        season: parseInt(match[1]),
        episode: parseInt(match[2])
    };
}

function isTVShow(name) {
    return /S\d{1,2}E\d{1,2}/i.test(name) ||
           /\bS\d{1,2}\b/i.test(name) ||
           /\bSeason\s*\d+/i.test(name) ||
           /\b\d{1,2}x\d{1,2}\b/i.test(name);
}

async function getPoster(name) {
    const clean = cleanTitle(name);
    // const year = extractYear(name);
    // const query = year ? `${clean} ${year}` : clean;
    // const type = isTVShow(name) ? "tv" : "movie";
    const query = clean;

    //if (posterCache[query])
        //return posterCache[query];

    let poster = "Checkerboard.png";

    const res = await fetch(`/api/tmdb_query_poster?query=${encodeURIComponent(clean)}`);

    const data = await res.json();

    if (data.results && data.results.length > 0) {
        if (data.results[0].poster_path) {
            poster = `https://image.tmdb.org/t/p/w500${data.results[0].poster_path}`;
        }
    }

    posterCache[query] = poster;
    savePosterCache();

    return poster;
}

function loadPosterAsync(item, imgElement) {
    posterQueue.push({ item, imgElement });
    processPosterQueue();
}

function processPosterQueue() {
    if (activeRequests >= MAX_REQUESTS) return;
    if (posterQueue.length === 0) return;

    const { item, imgElement } = posterQueue.shift();
    activeRequests++;

    getPoster(item.title).then(poster => {
        imgElement.src = poster;
        item.img = poster;
    }).finally(() => {
        activeRequests--;
        processPosterQueue();
    });
}