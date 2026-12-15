import type { Coordinate, Direction, Place, Route, RouteStep, Settings, Weather } from '../types';

const EARTH = 6371000;
export const toRad = (value: number) => value * Math.PI / 180;

export function distanceBetween(a: Coordinate, b: Coordinate): number {
  const dLat = toRad(b.lat - a.lat), dLng = toRad(b.lng - a.lng);
  const lat1 = toRad(a.lat), lat2 = toRad(b.lat);
  const h = Math.sin(dLat / 2) ** 2 + Math.cos(lat1) * Math.cos(lat2) * Math.sin(dLng / 2) ** 2;
  return EARTH * 2 * Math.atan2(Math.sqrt(h), Math.sqrt(1 - h));
}

export function bearingBetween(a: Coordinate, b: Coordinate): number {
  const lat1 = toRad(a.lat), lat2 = toRad(b.lat), dLng = toRad(b.lng - a.lng);
  return (Math.atan2(Math.sin(dLng) * Math.cos(lat2), Math.cos(lat1) * Math.sin(lat2) - Math.sin(lat1) * Math.cos(lat2) * Math.cos(dLng)) * 180 / Math.PI + 360) % 360;
}

const geometryCache = new WeakMap<Coordinate[], number[]>();

export function routeDistances(coordinates: Coordinate[]): number[] {
  const cached = geometryCache.get(coordinates);
  if (cached) return cached;
  const result = [0];
  for (let i = 1; i < coordinates.length; i++) result.push(result[i - 1] + distanceBetween(coordinates[i - 1], coordinates[i]));
  geometryCache.set(coordinates, result);
  return result;
}

export function positionAlongRoute(route: Route, progress: number): Coordinate {
  if (route.coordinates.length < 2) return route.destination.coordinate;
  const distances = routeDistances(route.coordinates);
  const value = Math.max(0, Math.min(progress, distances[distances.length - 1]));
  let low = 1, high = distances.length - 1;
  while (low < high) { const middle = (low + high) >> 1; if (distances[middle] < value) low = middle + 1; else high = middle; }
  const index = low;
  const start = route.coordinates[index - 1], end = route.coordinates[index];
  const fraction = (value - distances[index - 1]) / Math.max(1, distances[index] - distances[index - 1]);
  return { lat: start.lat + (end.lat - start.lat) * fraction, lng: start.lng + (end.lng - start.lng) * fraction };
}

/** Projects a GPS fix onto every segment, not just the nearest geometry vertex. */
export function nearestRoutePosition(route: Route, point: Coordinate) {
  let best = { distance: Infinity, progress: 0, index: 0 };
  const coordinates = route.coordinates, distances = routeDistances(coordinates);
  if (coordinates.length < 2) return best;
  for (let index = 1; index < coordinates.length; index++) {
    const a = coordinates[index - 1], b = coordinates[index];
    const latitude = toRad((a.lat + b.lat + point.lat) / 3);
    const bx = toRad(b.lng - a.lng) * Math.cos(latitude) * EARTH;
    const by = toRad(b.lat - a.lat) * EARTH;
    const px = toRad(point.lng - a.lng) * Math.cos(latitude) * EARTH;
    const py = toRad(point.lat - a.lat) * EARTH;
    const fraction = Math.max(0, Math.min(1, (px * bx + py * by) / Math.max(.0001, bx * bx + by * by)));
    const projected = { lat: a.lat + (b.lat - a.lat) * fraction, lng: a.lng + (b.lng - a.lng) * fraction };
    const distance = distanceBetween(point, projected);
    if (distance < best.distance) best = { distance, progress: distances[index - 1] + Math.hypot(bx, by) * fraction, index };
  }
  return best;
}

export function decodePolyline(encoded: string, precision = 6): Coordinate[] {
  let index = 0, lat = 0, lng = 0;
  const coordinates: Coordinate[] = [], factor = 10 ** precision;
  while (index < encoded.length) {
    let result = 0, shift = 0, byte: number;
    do { byte = encoded.charCodeAt(index++) - 63; result |= (byte & 0x1f) << shift; shift += 5; } while (byte >= 0x20);
    lat += result & 1 ? ~(result >> 1) : result >> 1;
    result = 0; shift = 0;
    do { byte = encoded.charCodeAt(index++) - 63; result |= (byte & 0x1f) << shift; shift += 5; } while (byte >= 0x20);
    lng += result & 1 ? ~(result >> 1) : result >> 1;
    coordinates.push({ lat: lat / factor, lng: lng / factor });
  }
  return coordinates;
}

function valhallaDirection(type: number): Direction {
  if ([3, 15].includes(type)) return 'left';
  if ([2, 10, 18].includes(type)) return 'right';
  if (type === 16) return 'slight-left';
  if ([9, 23].includes(type)) return 'slight-right';
  if (type === 14) return 'sharp-left';
  if (type === 11) return 'sharp-right';
  if ([12, 13].includes(type)) return 'uturn';
  if ([24, 25].includes(type)) return 'merge';
  if ([26, 27].includes(type)) return 'roundabout';
  if ([4, 5, 6].includes(type)) return 'arrive';
  if ([1, 2, 3].includes(type)) return 'depart';
  return 'straight';
}

async function fetchWithTimeout(url: string, options: RequestInit = {}, timeout = 12000) {
  const controller = new AbortController();
  const timer = setTimeout(() => controller.abort(), timeout);
  try { return await fetch(url, { ...options, signal: controller.signal }); }
  finally { clearTimeout(timer); }
}

export async function searchPlaces(query: string): Promise<Place[]> {
  const url = `https://nominatim.openstreetmap.org/search?format=jsonv2&limit=8&addressdetails=1&countrycodes=in&viewbox=68.0,37.0,97.5,6.0&bounded=1&q=${encodeURIComponent(query)}`;
  const response = await fetchWithTimeout(url, { headers: { Accept: 'application/json', 'Accept-Language': 'en' } }, 9000);
  if (!response.ok) throw new Error('Search service is unavailable');
  const results = await response.json();
  return results.filter((item: any) => item.address?.country_code === 'in').slice(0, 6).map((item: any, index: number) => ({
    id: `osm-${item.place_id || index}`, name: item.name || item.display_name.split(',')[0],
    address: item.display_name.split(',').slice(1, 4).join(',').trim() || item.display_name,
    coordinate: { lat: Number(item.lat), lng: Number(item.lon) }, kind: 'search' as const,
  }));
}

export async function planRoute(origin: Place, destination: Place, settings: Settings): Promise<Route> {
  if (settings.mapboxToken.trim()) {
    try { return await planMapbox(origin, destination, settings); }
    catch { /* Do not log a request exception: it can contain the tokenized URL. */ }
  }
  const body = {
    locations: [{ lat: origin.coordinate.lat, lon: origin.coordinate.lng }, { lat: destination.coordinate.lat, lon: destination.coordinate.lng }],
    costing: 'motorcycle', shortest: settings.routePreference === 'shortest', units: 'kilometers',
    costing_options: { motorcycle: { use_highways: settings.avoidHighways ? 0 : 1, use_tolls: settings.avoidTolls ? 0 : 1 } },
  };
  const response = await fetchWithTimeout('https://valhalla1.openstreetmap.de/route', {
    method: 'POST', headers: { 'Content-Type': 'application/json' }, body: JSON.stringify(body),
  }, 16000);
  if (!response.ok) throw new Error(`Routing service returned ${response.status}. Try the offline ride.`);
  const data = await response.json();
  const leg = data.trip?.legs?.[0];
  if (!leg || !data.trip?.summary) throw new Error(data.error || 'No motorcycle route found');
  const coordinates = decodePolyline(leg.shape, 6);
  const cumulative = routeDistances(coordinates);
  const steps: RouteStep[] = leg.maneuvers.map((m: any, index: number) => ({
    id: `v-${Date.now()}-${index}`, instruction: m.instruction, street: m.street_names?.[0] || destination.name,
    direction: valhallaDirection(m.type), distance: Number(m.length || 0) * 1000,
    duration: Number(m.time || 0), coordinate: coordinates[Math.min(m.begin_shape_index, coordinates.length - 1)],
    atDistance: cumulative[Math.min(m.begin_shape_index, cumulative.length - 1)] || 0,
    speedLimit: typeof m.speed_limit === 'number' ? m.speed_limit : undefined,
  }));
  return {
    id: `route-${Date.now()}`, name: `${origin.name} → ${destination.name}`, origin, destination, coordinates,
    distance: data.trip.summary.length * 1000, duration: data.trip.summary.time, steps,
    createdAt: Date.now(), provider: 'Valhalla', summary: leg.summary?.summary || 'Motorcycle route',
  };
}

async function planMapbox(origin: Place, destination: Place, settings: Settings): Promise<Route> {
  const excludes = [settings.avoidHighways ? 'motorway' : '', settings.avoidTolls ? 'toll' : ''].filter(Boolean).join(',');
  const coords = `${origin.coordinate.lng},${origin.coordinate.lat};${destination.coordinate.lng},${destination.coordinate.lat}`;
  const url = `https://api.mapbox.com/directions/v5/mapbox/driving/${coords}?steps=true&geometries=geojson&overview=full&voice_instructions=true&banner_instructions=true&alternatives=true${excludes ? `&exclude=${excludes}` : ''}&access_token=${encodeURIComponent(settings.mapboxToken)}`;
  const response = await fetchWithTimeout(url);
  if (!response.ok) throw new Error('Mapbox Directions request failed');
  const data = await response.json();
  if (!data.routes?.length) throw new Error(data.message || 'Mapbox found no route');
  const selected = settings.routePreference === 'shortest' ? data.routes.reduce((a: any, b: any) => a.distance < b.distance ? a : b) : data.routes[0];
  const coordinates = selected.geometry.coordinates.map((c: number[]) => ({ lng: c[0], lat: c[1] }));
  const cumulative = routeDistances(coordinates);
  const steps = selected.legs[0].steps.map((s: any, index: number) => {
    const coordinate = { lat: s.maneuver.location[1], lng: s.maneuver.location[0] };
    const nearest = coordinates.reduce((best: { d: number; i: number }, c: Coordinate, i: number) => distanceBetween(c, coordinate) < best.d ? { d: distanceBetween(c, coordinate), i } : best, { d: Infinity, i: 0 });
    const modifier = s.maneuver.modifier || '';
    const direction: Direction = s.maneuver.type === 'arrive' ? 'arrive' : s.maneuver.type === 'depart' ? 'depart' : s.maneuver.type.includes('roundabout') ? 'roundabout' : modifier.includes('uturn') ? 'uturn' : modifier.includes('slight left') ? 'slight-left' : modifier.includes('slight right') ? 'slight-right' : modifier.includes('sharp left') ? 'sharp-left' : modifier.includes('sharp right') ? 'sharp-right' : modifier === 'left' ? 'left' : modifier === 'right' ? 'right' : 'straight';
    return { id: `m-${Date.now()}-${index}`, instruction: s.maneuver.instruction, street: s.name || destination.name, direction, distance: s.distance, duration: s.duration, coordinate, atDistance: cumulative[nearest.i] || 0, speedLimit: typeof s.maxspeed === 'number' ? s.maxspeed : typeof s.maxspeed?.speed === 'number' ? s.maxspeed.speed : undefined,
      lanes: s.intersections?.[0]?.lanes?.map((lane: any) => ({ directions: lane.directions || [], active: !!lane.active })) };
  });
  return { id: `route-${Date.now()}`, name: `${origin.name} → ${destination.name}`, origin, destination, coordinates, distance: selected.distance, duration: selected.duration, steps, createdAt: Date.now(), provider: 'Mapbox', summary: selected.legs[0].summary || 'Mapbox route' };
}

export async function destinationWeather(place: Place): Promise<Weather> {
  const { lat, lng } = place.coordinate;
  const url = `https://api.open-meteo.com/v1/forecast?latitude=${lat}&longitude=${lng}&current=temperature_2m,weather_code,wind_speed_10m&daily=sunrise,sunset&timezone=auto&forecast_days=1`;
  const response = await fetchWithTimeout(url, {}, 8000);
  if (!response.ok) throw new Error('Weather unavailable');
  const data = await response.json();
  return { temperature: data.current.temperature_2m, weatherCode: data.current.weather_code, windSpeed: data.current.wind_speed_10m, sunrise: data.daily.sunrise[0], sunset: data.daily.sunset[0] };
}

export function formatDistance(meters: number, units: Settings['units'], precise = false): string {
  if (units === 'imperial') {
    const feet = meters * 3.28084;
    if (feet < 1000) return `${Math.max(10, Math.round(feet / 10) * 10)} ft`;
    return `${(meters / 1609.344).toFixed(precise ? 2 : 1)} mi`;
  }
  if (meters < 1000) return `${meters < 100 && !precise ? Math.max(10, Math.round(meters / 10) * 10) : Math.round(meters)} m`;
  return `${(meters / 1000).toFixed(precise ? 2 : 1)} km`;
}

export function formatSpeed(kmh: number, units: Settings['units']): string {
  return `${Math.round(units === 'imperial' ? kmh * 0.621371 : kmh)}`;
}

export function formatDuration(seconds: number): string {
  const hours = Math.floor(seconds / 3600), minutes = Math.floor((seconds % 3600) / 60);
  return hours ? `${hours}h ${minutes}m` : `${Math.max(0, minutes)} min`;
}

export function weatherLabel(code: number): string {
  if (code === 0) return 'Clear'; if (code <= 3) return 'Partly cloudy';
  if ([45, 48].includes(code)) return 'Fog'; if (code >= 51 && code <= 67) return 'Rain';
  if (code >= 71 && code <= 77) return 'Snow'; if (code >= 80) return 'Showers'; return 'Overcast';
}
