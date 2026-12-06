#include "import_cog.h"
#include "import_expr.h"

#include <common/standard.h>
#include <parse_expression/import.h>
#include <interpret_arithmetic/import_default.h>
#include <arithmetic/algorithm.h>
//#include "export_astg.h"

namespace parse_cog {

ExpressionImporter::ExpressionImporter(ucs::Netlist symbols, int region, bool autoDefine) : symbols(symbols) {
	this->region.push_back(region);
	this->autoDefine = autoDefine;
	this->needLabel.push_back(false);
}

ExpressionImporter::~ExpressionImporter() {
}

arithmetic::Expression ExpressionImporter::import_term(const parse_expression::expression::argument &syntax, tokenizer *tokens, int arg) const {
	if (syntax.type < 0 or syntax.type >= (int)expression_config::cfg->literals.size() or not syntax.ptr) {
		return arithmetic::Expression::undef();
	}

	std::string type = expression_config::cfg->literals[syntax.type].first;

	if (type == "constant") {
		std::string value = syntax.ptr->get<constant>().value;
		return arithmetic::import_constant(value, tokens);
	} else if (type == "literal" and (not needLabel.back() or arg != 0)) {
		std::string name = syntax.ptr->get<literal>().name;
		if (region.back() != 0) {
			name += "'" + std::to_string(region.back());
		}
		return arithmetic::import_literal(name, symbols, tokens, autoDefine);
	} else if (type == "label" or (type == "literal" and needLabel.back() and arg == 0)) {
		std::string name = syntax.ptr->get<label>().value;
		return arithmetic::Expression::labelOf(name);
	} else if (type == "ident") {
		std::string value = syntax.ptr->get<ident>().value;
		return arithmetic::import_constant(value, tokens);
	}
	internal("", "unsupported literal type '" + type + "'", __FILE__, __LINE__);
	return arithmetic::Expression::undef();
}

void ExpressionImporter::push_properties(parse_expression::operation op, const vector<parse_expression::expression::argument> &args, tokenizer *tokens) {
	if (op.is("", "'", "", "")) { // Region
		int value = -1;
		if (args.size() == 2u) {
			std::string str = args[1].ptr->to_string("");
			value = atoi(str.c_str());
		} else {
			if (tokens != nullptr) {
				tokens->error("operator ''' expects 2 arguments, found '" + ::to_string(args.size()) + "'", __FILE__, __LINE__);
			} else {
				error("", "operator ''' expects 2 arguments, found '" + ::to_string(args.size()) + "'", __FILE__, __LINE__);
			}
		}
		this->region.push_back(value);
	}

	this->needLabel.push_back(op.is("", "(", ",", ")"));
}

void ExpressionImporter::pop_properties(parse_expression::operation op) {
	if (op.is("", "'", "", "")) { // Region
		region.pop_back();
	}

	this->needLabel.pop_back();
}

arithmetic::Expression ExpressionImporter::import_unary(parse_expression::operation op, arithmetic::Expression expr, tokenizer *tokens) const {
	if (op.is("!", "", "", "")) {
		return !expr;
	} else if (op.is("~", "", "", "")) {
		return ~expr;
	} else if (op.is("+", "", "", "")) {
		return expr;
	} else if (op.is("-", "", "", "")) {
		return -expr;
	}
	return expr;
}

arithmetic::Expression ExpressionImporter::import_binary(parse_expression::operation op, arithmetic::Expression left, arithmetic::Expression right, tokenizer *tokens) const {
	if (op.is("", "", "|", "")) {
		return left | right;
	} else if (op.is("", "", "&", "")) {
		return left & right;
	} else if (op.is("", "", "^", "")) {
		return left ^ right;
	} else if (op.is("", "", "||", "")) {
		return left || right;
	} else if (op.is("", "", "&&", "")) {
		return left && right;
	} else if (op.is("", "", "^^", "")) {
		return booleanXor(left, right);
	} else if (op.is("", "", "==", "")) {
		return left == right;
	} else if (op.is("", "", "!=", "")) {
		return left != right;
	} else if (op.is("", "", "<", "")) {
		return left < right;
	} else if (op.is("", "", ">", "")) {
		return left > right;
	} else if (op.is("", "", "<=", "")) {
		return left <= right;
	} else if (op.is("", "", ">=", "")) {
		return left >= right;
	} else if (op.is("", "", "<<", "")) {
		return left << right;
	} else if (op.is("", "", ">>", "")) {
		return left >> right;
	} else if (op.is("", "", "+", "")) {
		return left + right;
	} else if (op.is("", "", "-", "")) {
		return left - right;
	} else if (op.is("", "", "*", "")) {
		return left * right;
	} else if (op.is("", "", "/", "")) {
		return left / right;
	} else if (op.is("", "", "%", "")) {
		return left % right;
	}
	internal("", "unrecognized operation " + op.to_string(), __FILE__, __LINE__);
	return left;
}

/*
TODO(edward.bingham) we don't have arithmetic support for conditionals inside expressions

arithmetic::Expression ExpressionImporter::import_ternary(parse_expression::operation op, std::vector<arithmetic::Expression> args, tokenizer *tokens) const {
	if (op.is("", "?", ":", "")) {
		return left | right;
	}
	internal("", "unrecognized operation", __FILE__, __LINE__);
	return left;
}*/


arithmetic::Expression ExpressionImporter::import_group(parse_expression::operation op, vector<arithmetic::Expression> args, tokenizer *tokens) const {
	if (op.is("[", "", ",", "]")) {
		return arithmetic::array(args);
	}
	internal("", "unrecognized operation", __FILE__, __LINE__);
	return arithmetic::Expression();
}

arithmetic::Expression ExpressionImporter::import_modifier(parse_expression::operation op, vector<arithmetic::Expression> args, tokenizer *tokens) const {
	// TODO(edward.bingham) See the parser, operator :: is not yet implemented

	/*if (op.is("", "!", "", "")) {     // Channel Send
		if (not args.empty()) {
			return arithmetic::memberCall("send", args);
		} else {
			error(__FILE__, __LINE__, nullptr, nullptr, "operator '!' expects at least one operand");
			return arithmetic::memberCall("send", {arithmetic::Expression::undef()});
		}
	// TODO(edward.bingham) This operator is specific to QDI languages (CHP, HSE, PRS, COG)
	} else*/ if (op.is("", "'", "", "")) { // Region
		// only affects properties
		return args[0];
	} else if (op.is("", ".", "", "")) { // Member
		return arithmetic::Expression(arithmetic::Operation::MEMBER, args);
	// DESIGN(edward.bingham) Move "this" into the first argument of the
	// function. So "a.b.c(d, e) becomes c(a.b, d, e). This seems like a
	// reasonable way to simplify things, and follows the early style of c++
	// function names.
	} else if (op.is("", "(", ",", ")")) { // Call, Validity, Truthiness
		if (args.empty()) {
			if (tokens != nullptr) {
				tokens->error("function call expects function name", __FILE__, __LINE__);
			} else {
				error("", "function call expects function name", __FILE__, __LINE__);
			}
			return arithmetic::Expression();
		}

		// Replace member calls
		if (args[0].top.isExpr() and args[0].getExpr(args[0].top.index)->func == arithmetic::Operation::MEMBER) {
			arithmetic::Operation op = *args[0].getExpr(args[0].top.index);

			arithmetic::Operand name = op.operands.back();
			op.operands.pop_back();

			if (op.operands.size() == 1u) {
				op.func = arithmetic::Operation::IDENTITY;
			}
			args[0].setExpr(op);
			args.insert(args.begin(), name);

			return arithmetic::Expression(arithmetic::Operation::MEMBER_CALL, args);
		}

		// Replace built-in functions
		if (args[0].isConstant()) {
			arithmetic::Value type = arithmetic::evaluateConstExpr(args[0], args[0].top);
			if (type.type != arithmetic::Value::LABEL) {
				if (tokens != nullptr) {
					tokens->error("function call expects typename", __FILE__, __LINE__);
				} else {
					error("", "function call expects typename", __FILE__, __LINE__);
				}
				return arithmetic::Expression();
			}

			if (type.sval == "valid") {
				if      (args.size() == 1u) { return arithmetic::Expression::vdd(); }
				else if (args.size() == 2u) { return arithmetic::isValid(args[1]); }
				else {
					if (tokens != nullptr) {
						tokens->error("valid() function expects 1 argument, found " + ::to_string(args.size()-1), __FILE__, __LINE__);
					} else {
						error("", "valid() function expects 1 argument, found " + ::to_string(args.size()-1), __FILE__, __LINE__);
					}
				}
			} else if (type.sval == "true") {
				if      (args.size() == 1u) { return arithmetic::Expression::boolOf(true); }
				else if (args.size() == 2u) { return arithmetic::isTrue(args[1]); }
				else {
					if (tokens != nullptr) {
						tokens->error("true() function expects 1 argument, found " + ::to_string(args.size()-1), __FILE__, __LINE__);
					} else {
						error("", "true() function expects 1 argument, found " + ::to_string(args.size()-1), __FILE__, __LINE__);
					}
				}
			} else if (type.sval == "bool" or type.sval == "wire" or type.sval == "fixed" or type.sval == "chan") { // Cast
				// TODO(edward.bingham) search through the defined types for the constructor
				if (args.size() != 2u) {
					if (tokens != nullptr) {
						tokens->error("type cast expects two arguments", __FILE__, __LINE__);
					} else {
						error("", "type cast expects two arguments", __FILE__, __LINE__);
					}
					return arithmetic::Expression();
				}

				return arithmetic::cast(type.sval, args[1]);
			}
		}

		return arithmetic::Expression(arithmetic::Operation::CALL, args);
	// END DESIGN
	} else if (op.is("", "[", ":", "]")) {
		return arithmetic::Expression(arithmetic::Operation::INDEX, args);
	}
	if (tokens != nullptr) {
		tokens->internal("unrecognized operation", __FILE__, __LINE__);
	} else {
		internal("", "unrecognized operation", __FILE__, __LINE__);
	}
	return arithmetic::Expression();
}

arithmetic::Expression import_expression(const parse_expression::expression &syntax, ucs::Netlist nets, tokenizer *tokens, int region, bool auto_define) {
	return ExpressionImporter(nets, region, auto_define).import_expression(syntax, tokens);
}

CompositionImporter::CompositionImporter(ucs::Netlist symbols, int region, bool autoDefine) : symbols(symbols) {
	this->region.push_back(region);
	this->autoDefine = autoDefine;
}

CompositionImporter::~CompositionImporter() {
}

arithmetic::Action CompositionImporter::import_assignment(const assignment &syntax, tokenizer *tokens) const {
	ExpressionImporter in(symbols, region.back(), autoDefine);

	arithmetic::Action result;
	if (syntax.operation.empty()) {
		result.lvalue = arithmetic::Expression::undef();
		if (syntax.left[0].valid) {
			result.rvalue = in.import_expression(syntax.left[0], tokens);
		}
	} else if (syntax.operation == "+") {
		if (syntax.left.size() > 0) {
			result.lvalue = in.import_expression(syntax.left[0], tokens);
		}
		result.rvalue = arithmetic::Expression::vdd();
	} else if (syntax.operation == "-") {
		if (syntax.left.size() > 0) {
			result.lvalue = in.import_expression(syntax.left[0], tokens);
		}
		result.rvalue = arithmetic::Expression::gnd();
	} else if (syntax.operation == "=") {
		if (syntax.left.size() > 0) {
			result.lvalue = in.import_expression(syntax.left[0], tokens);
		}
		if (syntax.right.valid) {
			result.rvalue = in.import_expression(syntax.right, tokens);
		}
	}
	return result;
}

arithmetic::Choice CompositionImporter::import_term(const parse_expression::expression::argument &syntax, tokenizer *tokens, int arg) const {
	if (syntax.type < 0 or syntax.type >= (int)expression_config::cfg->literals.size() or not syntax.ptr) {
		return arithmetic::Choice();
	}

	return arithmetic::Choice({{import_assignment(syntax.ptr->get<assignment>(), tokens)}});
}

void CompositionImporter::push_properties(parse_expression::operation op, const vector<parse_expression::expression::argument> &args, tokenizer *tokens) {
	if (op.is("", "'", "", "")) { // Region
		int value = -1;
		if (args.size() == 2u) {
			std::string str = args[1].ptr->to_string("");
			value = atoi(str.c_str());
		} else {
			if (tokens != nullptr) {
				tokens->error("operator ''' expects 2 arguments, found '" + ::to_string(args.size()) + "'", __FILE__, __LINE__);
			} else {
				error("", "operator ''' expects 2 arguments, found '" + ::to_string(args.size()) + "'", __FILE__, __LINE__);
			}
		}
		this->region.push_back(value);
	}
}

void CompositionImporter::pop_properties(parse_expression::operation op) {
	if (op.is("", "'", "", "")) { // Region
		region.pop_back();
	}
}

arithmetic::Choice CompositionImporter::import_modifier(parse_expression::operation op, vector<arithmetic::Choice> args, tokenizer *tokens) const {
	if (op.is("", "'", "", "")) {
		return args[0];
	}
	return parse_expression::Importer<arithmetic::Choice>::import_modifier(op, args, tokens);
}

arithmetic::Choice CompositionImporter::import_binary(parse_expression::operation op, arithmetic::Choice left, arithmetic::Choice right, tokenizer *tokens) const {
	if (op.is("", "", ":", "")) {
		return left | right;
	} else if (op.is("", "", ",", "")) {
		return left & right;
	}
	internal("", "unrecognized operation", __FILE__, __LINE__);
	return left;
}

arithmetic::Action import_assignment(const assignment &syntax, ucs::Netlist nets, tokenizer *tokens, int region, bool auto_define) {
	return CompositionImporter(nets, region, auto_define).import_assignment(syntax, tokens);
}

arithmetic::Choice import_composition(const parse_expression::expression &syntax, ucs::Netlist nets, tokenizer *tokens, int region, bool auto_define) {
	return CompositionImporter(nets, region, auto_define).import_expression(syntax, tokens);
}

chp::segment import_segment(chp::graph &dst, const parse_expression::expression &syntax, string func, int default_id, tokenizer *tokens, bool auto_define) {
	chp::segment result(false);
	result.cond = import_expression(syntax, dst, tokens, default_id, auto_define);
	if (func == "await" or func == "until" or func == "when" or func == "xuntil") {
		result.cond = arithmetic::isValid(result.cond);
	} else if (func == "if" or func == "unless" or func == "while" or func == "xunless") {
		result.cond = arithmetic::isTrue(result.cond);
	}
	petri::iterator t = dst.create(chp::transition(result.cond));
	result.nodes = petri::segment({{t}}, {{t}});
	return result;
}

chp::segment import_segment(chp::graph &dst, const assignment &syntax, int default_id, tokenizer *tokens, bool auto_define) {
	static const auto Vdd = arithmetic::Operand::vdd();

	chp::segment result(true);
	petri::iterator t = dst.create(chp::transition(Vdd,
		{{import_assignment(syntax, dst, tokens, default_id, auto_define)}}));
	result.nodes = petri::segment({{t}}, {{t}});
	return result;
}

arithmetic::SignatureTemplate import_typename(const parse_cog::type_name &syntax, ucs::Netlist nets, tokenizer *tokens, int region) {
	arithmetic::SignatureTemplate result;
	result.name = syntax.mod + "." + syntax.name;
	for (const auto &param : syntax.params) {
		result.params.push_back(import_expression(param, nets, tokens, region, false));
	}
	return result;
}

std::vector<arithmetic::InstanceTemplate> import_declaration(const parse_cog::declaration &syntax, ucs::Netlist nets, tokenizer *tokens, int region) {
	if (tokens != nullptr) {
		tokens->load(&syntax);
	}

	arithmetic::SignatureTemplate type = parse_cog::import_typename(syntax.type, nets, tokens, region);

	std::vector<arithmetic::InstanceTemplate> result;
	for (const auto &symbol : syntax.symbols) {
		result.push_back(arithmetic::InstanceTemplate(symbol.name, type));
		if (symbol.initial.valid) {
			result.back().defaultValue = parse_cog::import_expression(symbol.initial, nets, tokens, region, false);
		}
		for (const auto &bound : symbol.bounds) {
			result.back().type.bounds.push_back(parse_cog::import_expression(bound, nets, tokens, region, false));
		}
	}

	return result;
}

}

namespace chp {

chp::segment import_segment(chp::graph &dst, const parse_cog::composition &syntax, int default_id, tokenizer *tokens, bool auto_define) {
	if (tokens != nullptr) {
		tokens->load(&syntax);
	}
	bool arbiter = false;
	bool synchronizer = false;

	petri::Composition composition = petri::PARALLEL;
	if (syntax.level == parse_cog::composition::SEQUENCE or syntax.level == parse_cog::composition::INTERNAL_SEQUENCE) {
		composition = petri::SEQUENCE;
	} else if (syntax.level == parse_cog::composition::CONDITION) {
		composition = petri::CHOICE;
	} else if (syntax.level == parse_cog::composition::CHOICE) {
		composition = petri::CHOICE;
		arbiter = true;
	} else if (syntax.level == parse_cog::composition::PARALLEL) {
		composition = petri::PARALLEL;
	}

	chp::segment result(composition != petri::CHOICE);
	for (int i = 0; i < (int)syntax.branches.size(); i++) {
		chp::segment branch = import_segment(dst, syntax.branches[i].get(), default_id, tokens, auto_define);
		result = compose(dst, composition, result, branch, tokens, true);
	}

	if (syntax.branches.size() == 0) {
		petri::iterator from = dst.create(chp::place());

		result.nodes.source.push_back({from});
		result.nodes.sink.push_back({from});
	}

	// At this point, source and sink are likely *transitions*.
	// If this is a conditional composition, then they need to be
	// the places *before* those transitions. And if there aren't
	// any places before those transitions then we need to create
	// them

	if (result.nodes.source.size() > 1u and composition == petri::CHOICE) {
		petri::iterator from = dst.create(chp::place());
		// TODO(edward.bingham) Talk to Steven about this. This approach merges the
		// when and while loops into the larger conditional.

		for (const petri::region &r : result.nodes.source.regions) {
			if (r.nodes.size() == 1u and r.nodes[0].type == petri::place::type) {
				dst.connect(from, dst.next(r.nodes[0]));
				dst.connect(dst.prev(r.nodes[0]), from);
				dst.places[from.index].merge(petri::CHOICE, dst.places[r.nodes[0].index]);
				dst.erase(r.nodes[0]);
			} else {
				dst.connect(from, r);
			}
		}

		// vs this approach which just adds skips
		//dst.connect({{from}}, result.source.nodes);

		result.nodes.source = petri::bound({{from}});
	}

	if (result.nodes.sink.size() > 1u and composition == petri::CHOICE) {
		petri::iterator to = dst.create(chp::place());
		dst.connect(result.nodes.sink, {{to}});
		result.nodes.sink = petri::bound({{to}});
	}

	/*if ((int)syntax.branches.size() > 1) {
		cout << "BEFORE" << endl;
		cout << syntax.to_string() << endl;
		cout << result << endl << endl;

		cout << export_astg(dst).to_string() << endl << endl;
	}*/

	if ((arbiter or synchronizer) and syntax.branches.size() > 1u) {
		for (auto i = result.nodes.source.begin(); i != result.nodes.source.end(); i++) {
			for (auto j = i->begin(); j != i->end(); j++) {
				if (j->type != chp::place::type) {
					printf("%s:%d: internal: expected place\n", __FILE__, __LINE__);
				} else {
					if (arbiter) {
						dst.places[j->index].arbiter = true;
					}
					if (synchronizer) {
						//dst.places[j->index].synchronizer = true;
					}
				}
			}
		}
	}

	if (result.loop and composition == petri::CHOICE and not arbiter and not result.nodes.source.empty()) {
		arithmetic::Expression skipCond = result.cond;
		if (not skipCond.isNull()) {
			petri::iterator arrow = dst.create(chp::place());
			for (auto i = result.nodes.source.begin(); i != result.nodes.source.end(); i++) {
				petri::iterator skip = dst.create(chp::transition(skipCond));
				dst.connect(*i, skip);
				dst.connect(skip, arrow);
			}

			dst.connect(result.nodes.sink, {{arrow}});
			result.nodes.sink = petri::bound({{arrow}});
		}
		result.loop = false;
	}

	/*if ((int)syntax.branches.size() > 1) {
		cout << "AFTER" << endl;
		cout << result << endl << endl;

		cout << export_astg(dst).to_string() << endl << endl;
	}*/

	return result;
}

chp::segment import_segment(chp::graph &dst, const parse_cog::control &syntax, int default_id, tokenizer *tokens, bool auto_define) {
	if (tokens != nullptr) {
		tokens->load(&syntax);
	}
	if (syntax.region != "") {
		default_id = atoi(syntax.region.c_str());
	}

	chp::segment result(true);
	if (syntax.guard.valid and (syntax.kind == "await" or syntax.kind == "if" or syntax.kind == "when" or syntax.kind == "while")) {
		chp::segment sub = import_segment(dst, syntax.guard, syntax.kind, default_id, tokens, auto_define);
		result = compose(dst, petri::SEQUENCE, result, sub, tokens);
	}

	if (syntax.action.valid) {
		chp::segment sub = import_segment(dst, syntax.action, default_id, tokens, auto_define);
		result = compose(dst, petri::SEQUENCE, result, sub, tokens);
	}

	if ((syntax.kind == "when" or syntax.kind == "while")
		and not result.nodes.source.empty()) {
		result.loop = true;
		petri::iterator link = dst.create(chp::place());
		dst.connect(result.nodes.sink, {{link}});
		dst.connect({{link}}, result.nodes.source);
		result.nodes.domin = petri::bound({{link}});
		if (not result.nodes.reset.empty()) {
			result.nodes.source = result.nodes.reset;
			result.nodes.reset.clear();
		} else {
			result.nodes.source = petri::bound({{link}});
		}
		result.nodes.sink.clear();
	} else if ((syntax.kind == "until" or syntax.kind == "unless"
		or syntax.kind == "xuntil" or syntax.kind == "xunless")
			and not result.nodes.source.empty()) {
		result.loop = true;
		petri::iterator link = dst.create(chp::place());
		if (syntax.kind == "xuntil" or syntax.kind == "xunless") {
			dst.places[link.index].arbiter = true;
		}
		dst.connect(result.nodes.sink, {{link}});
		result.nodes.sink = petri::bound({{link}});
		result.nodes.domin = petri::bound({{link}});
	
		/*petri::bound oldSource = result.nodes.source;
		if (not result.nodes.reset.empty()) {
			result.nodes.source = result.nodes.reset;
			result.nodes.reset.clear();
		}
		result.nodes.source = dst.duplicateBound(petri::Composition::CHOICE, result.nodes.source);
		dst.connect({{link}}, oldSource);*/
	
		// TODO(edward.bingham) discuss this with Steven. Do we duplicate the first
		// transition or add a skip? Real hardware behaves as if the first transition
		// were duplicated.
		dst.connect({{link}}, result.nodes.source);
		if (not result.nodes.reset.empty()) {
			result.nodes.source = result.nodes.reset;
			result.nodes.reset.clear();
		} else {
			result.nodes.source = petri::bound({{link}});
		}
		petri::iterator start = dst.create(chp::transition());
		dst.connect(start, link);
		result.nodes.source = petri::bound({{start}});

		if (syntax.guard.valid) {
			chp::segment sub = import_segment(dst, syntax.guard, syntax.kind, default_id, tokens, auto_define);
			result = compose(dst, petri::SEQUENCE, result, sub, tokens);
		} else {
			result.nodes.sink.clear();
		}
	}

	return result;
}

chp::segment import_segment(chp::graph &dst, const parse_cog::declaration &syntax, int default_id, tokenizer *tokens, bool auto_define) {
	static const auto Vdd = arithmetic::Operand::vdd();
	if (tokens != nullptr) {
		tokens->load(&syntax);
	}

	arithmetic::Parallel para;

	std::vector<arithmetic::InstanceTemplate> decls = import_declaration(syntax, dst, tokens, default_id);
	for (const auto &decl : decls) {
		int uid = dst.netIndex(decl.name);
		if (uid >= 0) {
			if (tokens != nullptr) {
				tokens->error("symbol '" + decl.name + "' already exists", __FILE__, __LINE__);
			} else {
				error("", "symbol '" + decl.name + "' already exists", __FILE__, __LINE__);
			}
			continue;
		}
		uid = dst.create(chp::Symbol(decl, default_id));

		if (not decl.defaultValue.isUndef()) {
			para.actions.push_back(arithmetic::Action(arithmetic::Expression::varOf(uid), decl.defaultValue));
		}
	}

	chp::segment result(true);
	petri::iterator t = dst.create(chp::transition(Vdd, {para}));
	result.nodes = petri::segment({{t}}, {{t}});
	return result;
}

chp::segment import_segment(chp::graph &dst, const parse::syntax *syntax, int default_id, tokenizer *tokens, bool auto_define) {
	if (syntax != nullptr and syntax->valid) {
		if (syntax->is_a<parse_cog::composition>()) {
			return import_segment(dst, syntax->get<parse_cog::composition>(), default_id, tokens, auto_define);
		} else if (syntax->is_a<parse_cog::control>()) {
			return import_segment(dst, syntax->get<parse_cog::control>(), default_id, tokens, auto_define);
		} else if (syntax->is_a<parse_cog::assignment>()) {
			return import_segment(dst, syntax->get<parse_cog::assignment>(), default_id, tokens, auto_define);
		} else if (syntax->is_a<parse_cog::declaration>()) {
			return import_segment(dst, syntax->get<parse_cog::declaration>(), default_id, tokens, auto_define);
		}
	}
	return chp::segment(true);
}

void import_chp(chp::graph &dst, const parse_cog::composition &syntax, tokenizer *tokens, bool auto_define) {
	if (tokens != nullptr) {
		tokens->load(&syntax);
	}
	petri::segment result = import_segment(dst, syntax, 0, tokens, auto_define).nodes;

	dst.domin = result.domin;

	if (not result.reset.empty()) {
		result.source = result.reset;
		result.reset.clear();
	}

	vector<chp::state> reset;
	for (auto i = result.source.begin(); i != result.source.end(); i++) {
		chp::state rst;
		for (auto j = i->begin(); j != i->end(); j++) {
			if (j->type == chp::transition::type) {
				vector<petri::iterator> p = dst.prev(*j);
				if (p.empty()) {
					p.push_back(dst.create(chp::place()));
					dst.connect(p.back(), *j);
				}
				for (auto k = p.begin(); k != p.end(); k++) {
					rst.tokens.push_back(petri::token(k->index));
				}
			} else {
				rst.tokens.push_back(petri::token(j->index));
			}
		}
		reset.push_back(rst);
	}

	if (dst.reset.empty()) {
		dst.reset = reset;
	} else {
		vector<chp::state> prev = dst.reset;
		dst.reset.clear();

		for (auto i = prev.begin(); i != prev.end(); i++) {
			for (auto j = reset.begin(); j != reset.end(); j++) {
				dst.reset.push_back(chp::state::merge(*i, *j));
			}
		}
	}
}

}
