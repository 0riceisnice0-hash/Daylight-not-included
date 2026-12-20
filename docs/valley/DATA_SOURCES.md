# Valley data sources (TERRAIN, 20 Dec 2026). Read before shipping anything built from real-world data.

Everything real in the Valley map comes from the datasets below. Each was checked for commercial use (a paid Steam game) before any of it
was committed or built into the map. Raw downloads live in `Art/valley/source_data/<dataset>/` (not in git: re-download with
`python -I tools/valley_fetch.py dtm far osm`). Buildings are NOT real: every house in the game is fictional.

## 1. Terrain: Kartverket, Nasjonal høydemodell (National Terrain Model), DTM 1 m  — USED

| | |
|---|---|
| Dataset | Kartverket "Nasjonal høydemodell, Digital terrengmodell" (NHM DTM), 1 m grid, coverage `nhm_dtm_topo_25833` |
| Publisher / owner | Kartverket (Norwegian Mapping Authority), hoydedata@kartverket.no |
| Service | OGC WCS `https://wcs.geonorge.no/skwms1/wcs.hoyde-dtm-nhm-25833` (WCS 1.0.0 GetCoverage, GeoTIFF float32 metres) |
| Metadata | Geonorge "National Terrain Model 25833 WCS" (record 0f0a0f38-00c4-4213-a9e5-2d861dc4abb0, dated 2021-02-20): access "Åpne data", use "No conditions apply". Service capabilities: Fees `free`, AccessConstraints `None`. data.norge.no record "hoyde dtm1" (Kartverket): licence **CC BY 4.0**, access PUBLIC. |
| Version | No version number published; the service is continuously updated from the FKB-Laser point clouds. **Retrieved 2026-12-20** (keep the date as the version). |
| Licence | **Creative Commons Attribution 4.0 International (CC BY 4.0)**, https://creativecommons.org/licenses/by/4.0/ . Kartverket's terms of use (https://www.kartverket.no/en/api-and-data/terms-of-use): free products are CC BY 4.0, "for both commercial and non-commercial purposes". |
| Commercial use | **Yes** (CC BY 4.0, confirmed by Kartverket's terms page). No share-alike. Modifying (resampling, flattening plots, terracing) is allowed; we must say it was modified. |
| Attribution (put in credits + store page/README) | `Terrain: contains elevation data © Kartverket (Norwegian Mapping Authority), Nasjonal høydemodell DTM 1 m, CC BY 4.0, https://hoydedata.no. Modified: resampled, plots terraced and flattened for gameplay.` |
| Area | EPSG:25833 (ETRS89 / UTM zone 33N). Play area x 138000–145600, y 6652100–6658300 (7.6 x 6.2 km), 1 m tiles of 2 km. Far backdrop: x 131000–153000, y 6646000–6664000 resampled by the server to 10 m. |
| Not used | Aerial photos and detailed map layers from norgeskart.no / norgeibilder.no (licensed products, not cleared). The cached WMS map layers (zoom 12–20, Geovekst: need special permission). Place-name register (SSR) is not used. |

## 2. Roads, river, rail, landmarks: OpenStreetMap  — USED (geometry only, for layout)

| | |
|---|---|
| Dataset | OpenStreetMap via the Overpass API (`https://overpass-api.de/api/interpreter`): ways tagged highway, waterway, natural=water, railway, aerialway; named landmarks (Rjukan torg, Solspeilet, Krossobanen, Gvepseborg) in lat 59.855–59.905, lon 8.48–8.72 |
| Version | OSM base timestamp `2026-12-20T22:47:35Z` (saved as `Art/valley/source_data/osm/rjukan_osm_20261220.json`) |
| Licence | **Open Database License (ODbL) 1.0**, https://opendatacommons.org/licenses/odbl/ ; © OpenStreetMap contributors, https://www.openstreetmap.org/copyright |
| Commercial use | **Yes.** The game is a *Produced Work* under ODbL: it may be sold under any terms, with attribution. Share-alike applies only to a *derived database*: our extracted road/river polylines (`Art/valley/terrain/osm_layout.json`) are ODbL-licensed data and must stay available under ODbL if we ever publish them separately; that file is kept with this licence note. We do not ship OSM data as a database. |
| Attribution (credits + store page/README) | `Road and river layout based on map data © OpenStreetMap contributors, available under the Open Database License (openstreetmap.org/copyright).` |
| How used | Positions of the main road (Rv37 Sam Eydes gate/Fossoveien), side streets, the river Måna, the square, the real Solspeilet and Krossobanen positions. The game changes plots, adds/removes streets near the start area, and invents all buildings. |

## 3. Considered, not used

- **Copernicus DEM GLO-30** (30 m, free incl. commercial, attribution "produced using Copernicus WorldDEM-30 © DLR e.V. 2010-2014 and © Airbus Defence and Space GmbH 2014-2018 provided under COPERNICUS by the European Union and ESA; all rights reserved"). Not needed: Kartverket covers the whole area at 1 m and 10 m under a simpler licence.
- **hoydedata.no export page**: same data, but its download flow asks for an e-mail address. We use the public WCS instead (no account, no personal details).
- **Kartverket N50 Kartdata** (CC BY 4.0) would be a fallback for roads/rivers if ODbL ever becomes a problem.

## In the shipped game
Credits / README must carry both attribution lines above (lead: put them in the Valley Preview README and the in-game credits).

## How the data is used in the map (for the README)
- `/Game/Maps/Valley` is ONE always-loaded level (no World Partition): the 1.5 m landscape (7.56 x 6.05 km) and the 30 m far-mountain
  landscape (20.8 x 17.0 km) are both resident all the time. So the brief's "ridge outside the nearest streamed area" case is avoided by
  design, not tested; if the map ever moves to World Partition that test has to be run for real (OPTICS has a resident heightfield for it).
- Everything the game changed from the real terrain is listed with its maximum height change in `Art/valley/terrain/valley_layout.json`
  ("edits": terraces and pads, 0.038 km2 of 45.7 km2). Every building is fictional.
