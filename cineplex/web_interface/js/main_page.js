function openMediaOverlay(item) {
	const modal = document.getElementById("media-modal");

	document.getElementById("modal-title").innerText = item.title;
	document.getElementById("modal-poster").src = `/api/db/get_poster?mediaID=${item.id}`;

	const list = document.getElementById("modal-files");
	list.innerHTML = "";

	const meta = document.getElementById("modal-meta");
	const airing = document.getElementById("modal-airing");

	const seasons = new Set(
		item.files.filter((f) => f.season > 0).map((f) => f.season),
	).size;

	if (item.files.length === 1 && seasons === 0) {
		meta.textContent = "Movie";
	} else {
		meta.textContent = `${seasons} Season${seasons !== 1 ? "s" : ""} • ${item.files.length} Episodes`;
	}

    airing.textContent = `Started airing ${item.meta.begin_air_date}`;

	for (const file of item.files) {
		const episode = document.createElement("div");
		episode.className = "episode";

		const code = file.season > 0 ? `S${String(file.season).padStart(2, "0")}E${String(file.episode).padStart(2, "0")}` : "Movie";
		const filename = file.path.split(/[\\/]/).pop();
		episode.innerHTML = `
            <div class="episode-info">
                <div class="episode-code">${code}</div>
                <div class="episode-name">${filename}</div>
            </div>

            <button class="play-episode">▶</button>
        `;

		episode.querySelector(".play-episode").onclick = () => {
            const player = document.getElementById("player");
            const overlay = document.getElementById("player-overlay");
            player.src = `/api/stream_item?mediaID=${file.id}`;
            overlay.style.display = "grid";
            player.play();
		};

		list.appendChild(episode);
	}

	modal.classList.add("open");
}

function closeMediaOverlay() {
	document.getElementById("media-modal").classList.remove("open");
}

document.getElementById("modal-close").onclick = closeMediaOverlay;
document.getElementById("media-modal").onclick = function (e) {
	if (e.target === this) {
		closeMediaOverlay();
	}
};
document.getElementById("player").onerror = (e) => alert(`Failed to open video stream | Error: ${e}`);
document.getElementById("player-close").onclick = () => {
    const player = document.getElementById("player");
    const overlay = document.getElementById("player-overlay");
    player.pause();
    player.removeAttribute("src");
    player.load(); // releases the stream
    overlay.style.display = "none";
}

function createCard(item) {
	const card = document.createElement("div");
	card.className = "media-card";

	const img = document.createElement("img");
	img.loading = "lazy";
	img.alt = item.title;

	img.src = `/api/db/get_poster?mediaID=${encodeURIComponent(item.id)}`;

	img.onerror = () => {
		img.onerror = null;

		console.log("Loading fallback poster for", item.title);

		loadPosterAsync(item, img);
	};

	card.appendChild(img);
	card.insertAdjacentHTML(
		"beforeend",
		`
        <div class="media-overlay">
            <div class="play-button">▶</div>
        </div>
        <div class="media-info">
            <div class="media-title">
                ${item.title}
            </div>
            <div class="media-meta">
                ${item.meta.num_seasons > 0 ? `${item.meta.num_seasons} Season${item.meta.num_seasons !== 1 ? "s" : ""} • ${item.files.length} Episodes` : "Movie"}
            </div>
        </div>
        `,
	);

	card.onclick = () => {
		openMediaOverlay(item);
	};

	return card;
}

(async function () {
	const server_status = document.getElementById("server-status");
	const ping_result = await CineplexAPI.ping();
	server_status.innerText += " " + ping_result;
	if (ping_result != "success") {
		server_status.style.color = "red";
		return;
	}

	const remux_status_result = await CineplexAPI.remux_status();
	if (remux_status_result.error || !remux_status_result.success) {
		server_status.innerText = `Remux status ping: ${remux_status_result.error}`;
		server_status.style.color = "red";
		return;
	}

	const db_get_items_result = await CineplexAPI.db_get_items();
	if (db_get_items_result.error || !db_get_items_result.success) {
		server_status.innerText = `Could not fetch DB items: ${db_get_items_result.error}`;
		server_status.style.color = "red";
		return;
	}

	const tmdb_status_result = await CineplexAPI.tmdb_status();
	if (!tmdb_status_result.success) {
		server_status.innerText = `Could not access TMDB, some movie posters and metadata may be unavailable: ${tmdb_status_result.error}`;
		server_status.style.color = "yellow";
	}

	const grid = document.getElementById("library-grid");

	for (let i = 0; i < db_get_items_result.items.length; ++i) {
		const item = db_get_items_result.items[i];
		grid.appendChild(createCard(item));
	}
})();
