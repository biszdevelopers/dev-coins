import fs from "node:fs";
import path from "node:path";

const source = path.resolve("frontend/css/app.css");
const destinationDirectory = path.resolve("frontend/public/css");
const destination = path.join(destinationDirectory, "app.css");

fs.mkdirSync(destinationDirectory, { recursive: true });
fs.copyFileSync(source, destination);
console.log(`copied ${source} -> ${destination}`);
