// Get the room name from url and open the websocket connection
let roomName = window.location.pathname.split("/").pop();
let ws = new WebSocket(`/ws?room=${roomName}`);

// Client state
let player;
let currentVideoId = null;
let currentVideoStartTime = null;
let sortableInstance = null;
let localQueue = [];
let viewers_count = null;

// DOM elements
let input = null;
let dropdown = null;
let search_results = null;
let viewers = null;
let playButton = null;

window.onload = function () {
	input = document.getElementById("search-bar");
	input.addEventListener("keydown", (e) => {
		if (e.key === "Enter") search();
	});

	dropdown = document.getElementById("dropdown");
	// close dropdown if a click occurs somewhere else on the page
	document.addEventListener("click", (e) => {
		if (!e.target.closest("#search-wrap")) closeDropdown();
	});

	search_results = document.getElementById("search-results");

	viewers = document.getElementById("viewers");

	playButton = document.getElementById("play-button");

	// Render the page so the client can have the queue and the viewers
	// information
	renderQueue();
	renderViewers();

	// heartbeat
	setInterval(() => {
		if (ws.readyState === WebSocket.OPEN)
			ws.send(JSON.stringify({ message: "ping", payload: null }));
	}, 10000);
};

function openDropdown() {
	// Some svg animation taken from tailwindcss documentation
	search_results.innerHTML = `<div class="flex justify-center gap-2">
			<svg
				class="mr-3 -ml-1 size-5 animate-spin text-white"
				xmlns="http://www.w3.org/2000/svg"
				fill="none"
				viewBox="0 0 24 24"
			>
				<circle
					class="opacity-25"
					cx="12"
					cy="12"
					r="10"
					stroke="currentColor"
					stroke-width="4"
				></circle>
				<path
					class="opacity-75"
					fill="currentColor"
					d="M4 12a8 8 0 018-8V0C5.373 0 0 5.373 0 12h4zm2 5.291A7.962 7.962 0 014 12H0c0 3.042 1.135 5.824 3 7.938l3-2.647z"
				></path>
			</svg>
		</div>`;
	dropdown.classList.add("open");
}

function closeDropdown() {
	dropdown.classList.remove("open");
}

function isDropdownOpen() {
	return dropdown.classList.contains("open");
}

function renderQueue() {
	const view = document.getElementById("playlist-view");
	if (localQueue.length == 0) {
		view.innerHTML = "<li>Queue is empty :/</li>";
	} else {
		view.innerHTML = localQueue
			.map(
				(item, i) =>
					`<li data-index="${i}">
			<div class="item-content">
			  <span class="index">${i + 1}</span><div class="overflow-hidden"><div class="li-title">${item.title}</div></div>
			</div>
            <span class="font-mono text-sm">${formatDuration(item.duration)}</span>
			<button class="search-btn" onclick="window.open('https://youtube.com/watch/?v=${item.id}', '_blank')"><i class="bi bi-youtube text-xl"></i></button>
			<button class="delete-btn" onclick="askDelete(${i})"><i class="bi bi-trash text-xl"></i></button>
		  </li>`,
			)
			.join("");
		initSortable();
		setupMarquee();
	}
}

function setupMarquee() {
	document.querySelectorAll("#playlist-view li").forEach((li) => {
		const title = li.querySelector(".li-title");
		const container = title.parentElement;

		li.addEventListener("mouseenter", () => {
			const overflow = title.scrollWidth - container.clientWidth;

			if (overflow <= 0) return;

			// constant speed : 60px/s
			const duration = overflow / 60;

			title.style.transition = `transform ${duration}s linear`;
			title.style.transform = `translateX(-${overflow}px)`;
		});

		li.addEventListener("mouseleave", () => {
			title.style.transition = "transform .2s ease-out";
			title.style.transform = "translateX(0)";
		});
	});
}

function renderViewers() {
	viewers.innerHTML = `
			<div class="flex flex-row lg:flex-col items-center">
				<div
					class="h-12 w-12 lg:h-15 lg:w-15 rounded-full border-2 border-mist-900 bg-mist-600 shadow-lg shadow-mist-900"
				></div>
				<div
					class="flex w-16 h-20 lg:h-20 lg:w-25 rounded-l-full lg:rounded-bl-none lg:rounded-t-full border-2 border-b-0 border-mist-900 bg-mist-600 shadow-mist-900 shadow-lg items-center justify-center"
				>
					<span class="font-bold"></span>
				</div>
			</div>`.repeat(viewers_count);
}

// Initialisation API YouTube
function onYouTubeIframeAPIReady() {
	player = new YT.Player("player", {
		height: "100%",
		width: "100%",
		playerVars: { autoplay: 1, controls: 1 },
		events: {
			onReady: () => {
				// browsers often block autoplay if the player is not muted
				player.mute();
				forceSync();
			},
		},
	});
}

// Extraction ID
function extractId(url) {
	const reg =
		/(?:youtube\.com\/(?:[^\/]+\/.+\/|(?:v|e(?:mbed)?)\/|.*[?&]v=)|youtu\.be\/)([^"&?\/\s]{11})/i;
	const match = url.match(reg);
	return match ? match[1] : null;
}

function sendId(id) {
	req = { message: "add", payload: id };
	ws.send(JSON.stringify(req));
}

function search() {
	const id = extractId(input.value);
	if (id) sendId(id);
	else {
		req = { message: "search", payload: input.value };
		ws.send(JSON.stringify(req));
		openDropdown();
	}
}

function formatDuration(totalSeconds) {
	const hours = Math.floor(totalSeconds / 3600);
	const minutes = Math.floor((totalSeconds % 3600) / 60);
	const seconds = Math.floor(totalSeconds % 60);
	const fmt = new Intl.DurationFormat("en", { style: "digital" });
	return fmt.format({ hours, minutes, seconds });
}

// WebSocket Events
ws.onmessage = (event) => {
	console.log("Message received from server");
	data = JSON.parse(event.data);
	payload = data.payload;
	if (data.message == "sync") {
		console.log("Synchronizing");
		currentVideoId = payload.videoId;
		currentVideoStartTime = Date.now() - payload.elapsedTime;
		playButton.innerHTML = `<i class="bi bi-pause text-2xl"></i>`;
		forceSync();
		return;
	}
	if (data.message == "pause") {
		console.log("Pause: ");
		playButton.innerHTML = `<i class="bi bi-play-fill text-2xl"></i>`;
		player.pauseVideo();
	}
	if (data.message == "viewers") {
		console.log("Updating viewers");
		viewers_count = payload;
		if (viewers) renderViewers();
	}
	if (data.message == "queue") {
		console.log("Updating queue");
		localQueue = payload;
		renderQueue();
	}
	if (data.message == "search-response") {
		// TODO:
		// The information has already been fetched to be displayed in the dropdown.
		// We could add a 'addx' message that gives the id + title + duration.
		console.log(data.payload);
		if (payload.length == 0) {
			search_results.innerHTML = "<div> No result found :/</div>";
		} else {
			search_results.innerHTML = payload
				.map(
					(item, i) =>
						` <div class="flex gap-6 items-center p-2 hover:bg-mist-800 hover:cursor-pointer group"
										onclick="sendId('${item.id}')">
							<img
								src="${item.thumbnail}"
								class="h-[90px] rounded-md border-zinc-200 border-1"
							/>
							<div class="flex flex-1 text-zinc-100">
								${item.title}
							</div>
							<div class="font-mono text-sm text-zinc-200">
								${formatDuration(item.duration)}
							</div>
							<i
								class="hidden group-hover:inline bi bi-plus text-4xl"
							></i></div> `,
				)
				.join('<div class="flex border-b-1 border-zinc-500 my-2"></div>');
		}
	}
};

function initSortable() {
	const el = document.getElementById("playlist-view");
	if (sortableInstance) sortableInstance.destroy();

	sortableInstance = new Sortable(el, {
		animation: 150,
		ghostClass: "sortable-ghost",
		onEnd: function () {
			const items = el.querySelectorAll("li");
			const newQueue = Array.from(items).map((li) =>
				parseInt(li.dataset.index),
			);
			ws.send(JSON.stringify({ message: "reorder_queue", payload: newQueue }));
		},
	});
}

function forceSync() {
	if (
		player &&
		currentVideoId &&
		currentVideoStartTime &&
		player.loadVideoById
	) {
		const elapsed = Date.now() - currentVideoStartTime;
		if (player.getVideoData().video_id !== currentVideoId) {
			console.log("LOADING");
			player.loadVideoById({
				videoId: currentVideoId,
				startSeconds: elapsed / 1000,
			});
		} else {
			console.log("SEEKING");
			player.seekTo(elapsed / 1000);
		}
		player.playVideo();
	}
}

function askClearQueue() {
	req = { message: "clear", payload: null };
	ws.send(JSON.stringify(req));
}

function askNextVideo() {
	req = { message: "next", payload: null };
	ws.send(JSON.stringify(req));
}

function askPause() {
	req = { message: "pause", payload: null };
	ws.send(JSON.stringify(req));
}

function askDelete(index) {
	req = { message: "delete", payload: index };
	ws.send(JSON.stringify(req));
}
