let remuxMediaID = 0;

// TODO: fix poster with tmdb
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
			if (filename.includes("mkv")) { // cannot play in browser, give options
				document.getElementById("remux-overlay").style.display = "grid";
				document.getElementById("remux-download").href = `/api/stream_item?mediaID=${file.id}`;
				document.getElementById("remux-download").download = filename;
				remuxMediaID = file.id;
			}
			else {
				const player = document.getElementById("player");
				const overlay = document.getElementById("player-overlay");
				player.src = `/api/stream_item?mediaID=${file.id}`;
				overlay.style.display = "block";
				player.play();
			}
		};

		list.appendChild(episode);
	}

	modal.classList.add("open");
}

function closeMediaOverlay() {
	document.getElementById("media-modal").classList.remove("open");
}

function createCard(item) {
	const card = document.createElement("div");
	card.className = "media-card";

	const img = document.createElement("img");
	img.loading = "lazy";
	img.alt = item.title;

	img.src = `/api/db/get_poster?mediaID=asdklsadklj${encodeURIComponent(item.id)}`;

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
document.getElementById("remux-button").onclick = async () => {
	const overlay = document.getElementById("remux-overlay");
	const progress = document.getElementById("remux-progress");
	const progress_label = document.getElementById("remux-label");
	const status_text = document.getElementById("remux-status-text");
	const container = document.getElementById("remux-container");

	status_text.style.color = "white";
	overlay.style.display = "grid";
	status_text.innerText = "Please wait while content is remuxed"

	container.hidden = false;

	await CineplexAPI.remux(remuxMediaID);
	
	let current_spin = 0;

	const interval = setInterval(async () => {
		let remux_status = await CineplexAPI.remux_status();
		if (remux_status.success && remux_status.state != "Failed") {
			if (remux_status.progress == 100) {
				document.getElementById("remux-overlay").style.display = "none";
				container.hidden = true;
				clearInterval(interval);
				const player = document.getElementById("player");
				const overlay = document.getElementById("player-overlay");
				player.src = `/api/stream_item?mediaID=REMUX`;
				overlay.style.display = "grid";
				player.play();
				return;
			}
			else {
				const frames = [".", "..", "..."];
				progress_label.innerText = `Remuxing${frames[current_spin % frames.length]}`;
				++current_spin;
				progress.value = remux_status.progress;
			}
		}
		else {
			// document.getElementById("remux-overlay").style.display = "none";
			// container.hidden = true;
			progress.value = 0;
			status_text.innerText = "Failed to remux file!";
			status_text.style.color = "red";
			clearInterval(interval);
			return;
		}
	}, 1000);
};
document.getElementById("remux-download").onclick = () => { document.getElementById("remux-overlay").style.display = "none"; };
document.getElementById("remux-close").onclick = () => { document.getElementById("remux-overlay").style.display = "none"; }