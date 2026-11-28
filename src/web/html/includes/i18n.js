/*
Ahoy, https://ahoydtu.de
Creative Commons - https://creativecommons.org/licenses/by-nc-sa/4.0/deed
*/
const langObj = {
    de: "Deutsch", en: "English", fr: "Français", nl: "Nederlands"
}

function detectedLanguage() {
    const savedLang = localStorage.getItem("lang")
    if (savedLang && isLanguage(savedLang))
        return savedLang;

    const preferences = [...(navigator.langObj || []), navigator.language || ""];
    for (const preference of preferences) {
        const base = preference.toLowerCase().split("-")[0]
        if (isLanguage(base)) {
            localStorage.setItem("lang", base);
            return base;
        }
    }

    return "en";
}

function isLanguage(value) {
    return Object.prototype.hasOwnProperty.call(langObj, value)
}

(() => {
    const loader = document.currentScript
    let dictPromise = null
    let currentLang = null

    async function getDictionary(language) {
        if (!isLanguage(language))
            throw new Error("Unsupported language: " + language)
        const response = await fetch(`/i18n/${language}.json?v={#VERSION}`)
        if (!response.ok)
            throw new Error(`HTTP error ${response.status} loading ${language}.json`)
        const payload = await response.json()
        if (!Array.isArray(payload) || !Array.isArray(payload[1]) || !payload[1].every(value => typeof value === "string"))
            throw new Error("Invalid language dictionary format")
        return { language, words: payload[1] }
    }

    function translateMarkup(words) {
        const marker = /@\{(\d+)\}@/g;
        const tree = document.createTreeWalker(document.documentElement, NodeFilter.SHOW_TEXT)
        const nodes = []
        for (let node = tree.nextNode(); node; node = tree.nextNode()) {
            if (!node.parentElement.closest("script,style")) nodes.push(node)
        }
        for (const node of nodes) {
            const matches = [...node.data.matchAll(marker)]
            for (const match of matches.reverse()) {
                const range = document.createRange()
                range.setStart(node, match.index)
                range.setEnd(node, match.index + match[0].length)
                const fragment = range.createContextualFragment(words[Number(match[1])])
                range.deleteContents()
                range.insertNode(fragment)
            }
        }

        const decoder = document.createElement("textarea")
        for (const element of document.querySelectorAll("*")) {
            for (const attribute of element.attributes) {
                const value = attribute.value.replace(marker, (_, id) => {
                    decoder.innerHTML = words[Number(id)]
                    return decoder.value
                })
                if (value !== attribute.value) element.setAttribute(attribute.name, value)
            }
        }
    }

    async function runTranslation() {
        try {
            const lang = detectedLanguage();
            if (!dictPromise || lang !== currentLang) {
                currentLang = lang;
                dictPromise = getDictionary(lang).then(dict => {
                    document.documentElement.lang = dict.language;
                    return dict;
                });
            }
            const dict = await dictPromise;
            translateMarkup(dict.words);
        } catch (error) {
            dictPromise = null;
            currentLang = null;
            console.error("translation failed:", error);
        }
    }

    const observer = new MutationObserver(() => {
        observer.disconnect();
        runTranslation().finally(() => {
            observer.observe(document.documentElement, { childList: true, subtree: true });
        });
    });

    observer.observe(document.documentElement, { childList: true, subtree: true });
    runTranslation();
})();
