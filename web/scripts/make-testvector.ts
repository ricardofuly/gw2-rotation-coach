// Regenerates schema/testdata/{example.json,example.sharecode.txt} from the example rotation.
import { readFileSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
import { encodeShareCode } from "../src/model/shareCode";
import type { Rotation } from "../src/model/rotation";

const root = resolve(import.meta.dirname, "../..");
const rot = JSON.parse(readFileSync(resolve(root, "rotations/elementalist/weaver/example-demo-weaver.json"), "utf8")) as Rotation;
writeFileSync(resolve(root, "schema/testdata/example.json"), JSON.stringify(rot, null, 2) + "\n");
writeFileSync(resolve(root, "schema/testdata/example.sharecode.txt"), (await encodeShareCode(rot)) + "\n");
console.log("test vector written");
