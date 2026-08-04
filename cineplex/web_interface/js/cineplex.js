const CineplexAPI = {
    /**
     * @summary Pings the Cineplex server
     * @returns Promise templated on string with a message containing result
     */
    ping: async function() {
        try {
            const resp = await fetch("/api/ping");
            if (!resp.ok) {
                throw new Error(`Response status: ${resp.status}`);
            }

            const result = await resp.json();
            return result['success'] == true ? "success" : "server down";
        } catch (er) {
            return er.message;
        }
    },
    remux: async function(media_id) {
        try {
            const resp = await fetch(`/api/remux?mediaID=${encodeURIComponent(media_id)}`);
            if (!resp.ok) {
                throw new Error(`Response status: ${resp.status}`);
            }

            const result = await resp.json();
            return result;
        } catch (er) {
            return { error: er.message };
        }
    },
    remux_status: async function() {
        try {
            const resp = await fetch("/api/remux_status");
            if (!resp.ok) {
                throw new Error(`Response status: ${resp.status}`);
            }

            const result = await resp.json();
            return result;
        } catch (er) {
            return { error: er.message };
        }
    },
    db_get_items: async function() {
        try {
            const resp = await fetch("/api/db/get_items");
            if (!resp.ok) {
                throw new Error(`Response status: ${resp.status}`);
            }

            const result = await resp.json();
            return result;
        } catch (er) {

            return { error: er.message };
        }
    },
    tmdb_status: async function() {
        try {
            const resp = await fetch("/api/tmdb_status");
            if (!resp.ok) {
                throw new Error(`Response status: ${resp.status}`);
            }

            const result = await resp.json();
            return result;
        } catch (er) {
            return { error: er.message };
        }
    }
};